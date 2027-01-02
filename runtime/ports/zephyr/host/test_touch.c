/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit's logo and rings as pads that feel a finger, and its first row of LEDs as one
 * that measures light, from the board's table through the drivers and the glue, over a model
 * of the chip.  A pad that is let go comes up after a time of its own, which a finger makes
 * longer, and the row sooner the more light there is, if its columns are high.  The model has
 * what the specification says: a watcher of an edge has its pad as an input; a task of the
 * counter takes effect at an edge of the slow clock, half a step to one and a half behind it,
 * and of two that take effect at one edge it is not known which is first; the counter counts
 * while it runs and keeps its value.  Time is in nanoseconds, and a handler can be late.  One
 * could come wherever no lock is, so what it shares with a caller is changed under a lock.
 */

#include <stdio.h>
#include <stdlib.h>

#include "board.h"
#include "fake_touch.h"
#include "light.h"
#include "load_two.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "touch.h"

#define	US		UINT64_C(1000)
#define	MS		(1000 * US)
#define	STEP		UINT64_C(30518)		/* of the slow clock */
#define	NEVER		UINT64_MAX
#define	COUNTER		((NRF_RTC_Type *)DT_REG_ADDR(FAKE_rtc2))
#define	WATCHERS	((NRF_GPIOTE_Type *)DT_REG_ADDR(FAKE_gpiote))

enum { WATCHER = 3, EVENT = 40 + WATCHER, EVENT_AT = 500, STOP_AT = 600, WIRE = 9 };
/* What a name's pad is, by the board's pinout. */
static const struct {
	const char	*name;
	uint32_t	 pad;
} names[] = { { "LOGO", 32 + 4 }, { "TOUCH0", 2 }, { "TOUCH1", 3 }, { "TOUCH2", 4 } };
enum { NAMES = SMLM_PIN_COUNT(names), OWN = 120, FINGER = 400 };
enum { ROW = 21, LEVELS_OFF = 3 };
/* The longest that light is measured, and the time by which a caller finds it over. */
#define	LIGHT_MOST	(SMLM_LIGHT_MOST * STEP)
#define	LIGHT_OVER	(17 * MS)
static const uint32_t columns[] = { 28, 11, 31, 32 + 5, 30 };

static uint64_t		clock_now;
static struct {
	bool		is_low;		/* driven */
	bool		is_high;	/* driven */
	bool		is_read;	/* its buffer is on */
	uint64_t	own, finger;	/* what it takes to come up; 0, held high */
	uint64_t	let_go;		/* when, or NEVER */
	bool		rose;		/* since; a finger that comes then is the next look's */
} pads[SMLM_ZEPHYR_PADS];
static struct {
	uint32_t	pad;
	bool		is_set, is_on, event;
} watcher;
static struct {
	bool		runs;
	uint32_t	value;
	uint64_t	from;		/* the edge that it runs from */
	uint64_t	start, stop;	/* when each task takes effect, or NEVER */
	bool		goes_on;	/* past a stop that came with a start */
} counter;
static bool		wire_on;
static struct k_timer	*turns;
static uint64_t		due, period;
static uint32_t		locks, rings, late_us, expiries;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

uint32_t
irq_lock(void)
{
	return (locks++);
}

void
irq_unlock(uint32_t before)
{
	locks = before;
}

uint32_t
k_cycle_get_32(void)
{
	return ((uint32_t)(clock_now / STEP));
}

void
k_panic(void)
{
	abort();
}

void
smlm_zephyr_doorbell_ring(void)
{
	rings++;
}

static void	changed(uint32_t pad);
static void	pass(uint64_t time);

/* Interrupts go on in it. */
void
k_busy_wait(uint32_t us)
{
	CHECK(locks == 0);
	pass(us * US);
}

/* The plain pads: the row of the light and its columns are driven here, and a load lets go. */
void
smlm_zephyr_pin_release(uint32_t pin)
{
	pads[pin].is_low = pads[pin].is_high = pads[pin].is_read = false;
	changed(pin);
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	CHECK(!(watcher.is_on && watcher.pad == pin) && "a pad driven under its watcher");
	pads[pin].is_low = !high;
	pads[pin].is_high = high;
	pads[pin].is_read = true;
	changed(pin);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	(void)pin;
	return (false);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

const uint32_t smlm_zephyr_tick_hz = 32768;

uint64_t
smlm_zephyr_now(void)
{
	return (0);
}

/* ------------------------------------------------------------------------ the counter */

/* What was asked of the counter and has come since. */
static void
settle(void)
{
	if (counter.start <= clock_now && counter.start < counter.stop) {
		if (!counter.runs)
			counter.from = counter.start;
		counter.runs = true;
		counter.start = NEVER;
	}
	if (counter.stop <= clock_now) {
		if (counter.runs)
			counter.value += (uint32_t)((counter.stop - counter.from) / STEP);
		counter.runs = false;
		counter.stop = NEVER;
		settle();
	}
}

/* When a task that is asked for now takes effect. */
static uint64_t
edge_for(void)
{
	settle();
	return ((clock_now + STEP / 2 + STEP - 1) / STEP * STEP);
}

/* The pad's own edge, which must not meet the start of its time. */
static void
stop_by_wire(void)
{
	counter.stop = edge_for();
	CHECK(counter.start != counter.stop && "an edge that the start may undo");
}

uint32_t
nrf_rtc_counter_get(const NRF_RTC_Type *rtc)
{
	CHECK(rtc == COUNTER);
	settle();
	return ((counter.value + (counter.runs ? (uint32_t)((clock_now - counter.from) / STEP) : 0)) &
	    0xffffff);
}

void
nrf_rtc_task_trigger(NRF_RTC_Type *rtc, nrf_rtc_task_t task)
{
	const uint64_t at = edge_for();

	CHECK(rtc == COUNTER);
	if (task == NRF_RTC_TASK_START) {
		CHECK(counter.stop != at && "a start that the stop before it may undo");
		counter.start = at;
		counter.goes_on = false;
	} else if (counter.start == at) {
		counter.goes_on = true;
	} else {
		counter.stop = at;
	}
}

uint32_t
nrf_rtc_task_address_get(const NRF_RTC_Type *rtc, nrf_rtc_task_t task)
{
	CHECK(rtc == COUNTER && task == NRF_RTC_TASK_STOP);
	return (STOP_AT);
}

void
nrf_rtc_prescaler_set(NRF_RTC_Type *rtc, uint32_t value)
{
	CHECK(rtc == COUNTER && value == 0);
}

/* ----------------------------------------------------------------- the pads and the wire */

static bool
is_floating(uint32_t pad)
{
	return (!pads[pad].is_low || (watcher.is_on && watcher.pad == pad));
}

static uint64_t
up_at(uint32_t pad)
{
	if (pads[pad].let_go == NEVER)
		return (NEVER);
	for (uint32_t i = 0; pad == ROW && i < SMLM_PIN_COUNT(columns); i++)
		if (!pads[columns[i]].is_high)
			return (NEVER);
	return (pads[pad].let_go + pads[pad].own + pads[pad].finger);
}

static bool
is_up(uint32_t pad)
{
	return (is_floating(pad) && (pads[pad].rose || up_at(pad) <= clock_now));
}

/* The pad is driven no longer, or is again. */
static void
changed(uint32_t pad)
{
	if (!is_floating(pad)) {
		pads[pad].let_go = NEVER;
		pads[pad].rose = false;
	} else if (pads[pad].let_go == NEVER) {
		pads[pad].let_go = clock_now;
	}
}

void
nrf_gpio_cfg_default(uint32_t pad)
{
	CHECK(pad < SMLM_ZEPHYR_PADS);
	pads[pad].is_low = pads[pad].is_high = pads[pad].is_read = false;
	changed(pad);
}

void
nrf_gpio_pin_clear(uint32_t pad)
{
	CHECK(pad < SMLM_ZEPHYR_PADS);
}

void
nrf_gpio_cfg(uint32_t pad, int direction, int input, int pull, int drive, int sense)
{
	CHECK(direction == NRF_GPIO_PIN_DIR_OUTPUT && input == NRF_GPIO_PIN_INPUT_CONNECT &&
	    pull == NRF_GPIO_PIN_NOPULL && drive == NRF_GPIO_PIN_S0S1 &&
	    sense == NRF_GPIO_PIN_NOSENSE);
	pads[pad].is_low = pads[pad].is_read = true;
	changed(pad);
}

uint32_t
nrf_gpio_pin_read(uint32_t pad)
{
	CHECK(pads[pad].is_read && "a level without its buffer");
	return (is_up(pad));
}

nrf_gpiote_event_t
nrf_gpiote_in_event_get(uint8_t which)
{
	return (40u + which);
}

void
nrf_gpiote_event_configure(NRF_GPIOTE_Type *gpiote, uint32_t which, uint32_t pad,
    nrf_gpiote_polarity_t polarity)
{
	CHECK(gpiote == WATCHERS && which == WATCHER && polarity == NRF_GPIOTE_POLARITY_LOTOHI);
	CHECK(!watcher.is_on && "a watcher given a pad while it has one");
	CHECK(locks > 0 && "a pad timed without a lock");
	watcher.pad = pad;
	watcher.is_set = true;
}

/* The watcher may tell of an edge that none was, as it gets its pad. */
void
nrf_gpiote_event_enable(NRF_GPIOTE_Type *gpiote, uint32_t which)
{
	CHECK(gpiote == WATCHERS && which == WATCHER && watcher.is_set);
	watcher.is_on = true;
	watcher.event = true;
	changed(watcher.pad);
	CHECK(!wire_on && "a start that its own stop undoes");
}

void
nrf_gpiote_te_default(NRF_GPIOTE_Type *gpiote, uint32_t which)
{
	CHECK(gpiote == WATCHERS && which == WATCHER);
	CHECK(locks > 0 && "a pad given up without a lock");
	watcher.is_set = watcher.is_on = false;
	changed(watcher.pad);
}

bool
nrf_gpiote_event_check(const NRF_GPIOTE_Type *gpiote, nrf_gpiote_event_t event)
{
	CHECK(gpiote == WATCHERS && event == EVENT);
	return (watcher.event);
}

void
nrf_gpiote_event_clear(NRF_GPIOTE_Type *gpiote, nrf_gpiote_event_t event)
{
	CHECK(gpiote == WATCHERS && event == EVENT);
	watcher.event = false;
}

uint32_t
nrf_gpiote_event_address_get(const NRF_GPIOTE_Type *gpiote, nrf_gpiote_event_t event)
{
	CHECK(gpiote == WATCHERS && event == EVENT);
	return (EVENT_AT);
}

nrfx_gpiote_t fake_watchers;

int
nrfx_gpiote_channel_alloc(nrfx_gpiote_t *instance, uint8_t *which)
{
	CHECK(instance == &fake_watchers);
	*which = WATCHER;
	return (0);
}

int
nrfx_gppi_conn_alloc(uint32_t event, uint32_t task, nrfx_gppi_handle_t *handle)
{
	CHECK(event == EVENT_AT && task == STOP_AT);
	*handle = WIRE;
	return (0);
}

void
nrfx_gppi_conn_enable(nrfx_gppi_handle_t handle)
{
	CHECK(handle == WIRE);
	wire_on = true;
}

void
nrfx_gppi_conn_disable(nrfx_gppi_handle_t handle)
{
	CHECK(handle == WIRE);
	wire_on = false;
}

/* -------------------------------------------------------------------------- the time */

void
k_timer_start(struct k_timer *timer, uint32_t first, uint32_t every)
{
	CHECK(locks > 0);
	turns = timer;
	due = (clock_now / STEP + first) * STEP;
	period = every * STEP;
}

void
k_timer_stop(struct k_timer *timer)
{
	CHECK(turns == NULL || timer == turns);
	turns = NULL;
}

/* Lets time pass to the moment at, with the edges of the watched pad that lie before. */
static void
go_to(uint64_t at)
{
	const uint64_t up = watcher.is_on && !pads[watcher.pad].rose ? up_at(watcher.pad) : NEVER;

	if (up > clock_now && up <= at) {
		clock_now = up;
		watcher.event = pads[watcher.pad].rose = true;
		if (wire_on)
			stop_by_wire();
	}
	if (at > clock_now)
		clock_now = at;
}

static void
pass(uint64_t time)
{
	const uint64_t end = clock_now + time;

	while (turns != NULL && due <= end) {
		const uint64_t at = due;

		go_to(at + late_us * US);
		due = at + period;
		expiries++;
		locks++;
		turns->expired(turns);
		locks--;
	}
	go_to(end);
}

/* ------------------------------------------------------------------------- the board */

static smlm_touch_t	places[NAMES];

static const smlm_device_t *
entry_of(uint32_t name)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *const entry = &smlm_board.devices[i];

		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Touch_pad] &&
		    strcmp(entry->name, names[name].name) == 0)
			return (entry);
	}
	CHECK(false && "no such entry");
	return (NULL);
}

static bool
down(uint32_t name)
{
	return (entry_of(name)->calls[SMLM_KINDS_OPERATION_Touch_pad_down](&places[name], 0, 0,
	    0) != 0);
}

static void
start(void)
{
	late_us = 0;
	for (uint32_t i = 0; i < SMLM_ZEPHYR_PADS; i++) {
		pads[i].own = OWN * US;
		pads[i].finger = 0;
	}
	for (uint32_t i = 0; i < NAMES; i++)
		entry_of(i)->configure(entry_of(i)->state, entry_of(i)->ready, &places[i], NULL,
		    NULL, SMLM_KINDS_END_Touch_pad_release);
	for (uint32_t i = 0; i < NAMES; i++)
		(void)down(i);
	pass(100 * MS);
}

static void
stop(void)
{
	for (uint32_t i = 0; i < NAMES; i++)
		entry_of(i)->reset(&places[i], SMLM_KINDS_END_Touch_pad_release);
	CHECK(turns == NULL && watcher.is_on == wire_on);
	for (uint32_t i = 0; i < NAMES; i++)
		CHECK(!pads[names[i].pad].is_low && !pads[names[i].pad].is_read);
	/* Light that is measured goes on. */
	if (watcher.is_on) {
		CHECK(watcher.pad == ROW);
		return;
	}
	/*
	 * A counter that was told to stop does so within two steps, unless it was told to start
	 * within the same one.
	 */
	pass(2 * STEP);
	settle();
	CHECK(!counter.runs || counter.goes_on);
}

/* Each name has its pad and that alone, and a turn of its own. */
static void
test_table(void)
{
	uint32_t turns_of = 0, count = 0;

	for (uint32_t i = 0; i < NAMES; i++) {
		const smlm_unit_t *const unit = &smlm_board.units[entry_of(i)->unit];
		const uint32_t turn = smlm_number_of(entry_of(i)->state);

		CHECK(unit->pin_count == 1 && unit->pins[0] == names[i].pad);
		CHECK(!unit->firmware && entry_of(i)->ready != NULL);
		CHECK(turn < SMLM_TOUCH_TURNS && smlm_touch_pins[turn] == names[i].pad);
		turns_of |= 1u << turn;
	}
	CHECK(turns_of == (1u << NAMES) - 1);
	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		count += smlm_board.devices[i].kind == &smlm_kinds_table[SMLM_KINDS_KIND_Touch_pad];
	CHECK(count == NAMES);
}

/* A finger on each pad, whenever it comes, and with every handler a millisecond late. */
static void
test_touch(void)
{
	for (uint32_t late = 0; late <= 1000; late += 500)
		for (uint32_t i = 0; i < NAMES; i++)
			for (uint64_t phase = 0; phase < 10 * MS; phase += 777 * US) {
				start();
				late_us = late;
				pass(phase);
				CHECK(!down(i));
				rings = 0;
				pads[names[i].pad].finger = FINGER * US;
				pass(30 * MS + late * US);
				CHECK(rings == 1);
				for (uint32_t other = 0; other < NAMES; other++)
					CHECK(down(other) == (other == i));
				pads[names[i].pad].finger = 0;
				pass(30 * MS + late * US);
				CHECK(rings == 2 && !down(i));
				stop();
			}
}

/* Handlers of every lateness within a millisecond, a minute of them, touch nothing. */
static void
test_late(void)
{
	start();
	rings = 0;
	for (uint32_t i = 0; i < 6000; i++) {
		late_us = i * 7919 % 1000;
		pass(10 * MS);
	}
	CHECK(rings == 0);
	stop();
}

/*
 * A finger of any time touches its own pad alone, also one with which the pad comes up as its
 * turn ends, beside the start of the next one's time.
 */
static void
test_any_finger(void)
{
	for (uint64_t finger = 250; finger < 2400; finger += finger < 2000 ? 97 : 3) {
		start();
		pads[names[1].pad].finger = finger * US;
		pass(50 * MS);
		rings = 0;
		pass(500 * MS);
		for (uint32_t i = 0; i < NAMES; i++)
			CHECK(down(i) == (i == 1));
		CHECK(rings == 0);
		stop();
	}
}

/* A pad that something holds: to ground, which is a touch, and high, which is none. */
static void
test_held(void)
{
	start();
	pads[names[1].pad].finger = NEVER / 4;
	pass(30 * MS);
	CHECK(down(1));
	pads[names[1].pad].finger = 0;
	pads[names[2].pad].own = 0;
	pass(30 * MS);
	CHECK(!down(1) && !down(2));
	pass(1000 * MS);
	CHECK(!down(2));
	stop();
}

/* The end of one pad leaves another that is timed meanwhile to its time. */
static void
test_end_beside(void)
{
	uint32_t beside = 0;

	for (uint64_t phase = 0; phase < 10 * MS; phase += 333 * US) {
		start();
		pass(phase);
		for (uint32_t i = 0; i < NAMES; i++) {
			const bool is_another = watcher.is_on && watcher.pad != names[i].pad;

			entry_of(i)->reset(&places[i], SMLM_KINDS_END_Touch_pad_release);
			CHECK(watcher.is_on == is_another && wire_on == is_another);
			beside += is_another;
		}
		stop();
	}
	CHECK(beside > 0);
}

/* A touched pad costs the interrupts of its turns and no other. */
static void
test_cost(void)
{
	start();
	expiries = rings = 0;
	pass(1000 * MS);
	CHECK(expiries <= 444 && rings == 0);
	stop();
}

/* ------------------------------------------------------------------------- the light */

static const smlm_device_t *
row(void)
{
	const smlm_device_t *found = NULL;

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		if (smlm_board.devices[i].kind == &smlm_kinds_table[SMLM_KINDS_KIND_Light_row]) {
			CHECK(found == NULL && "one row");
			found = &smlm_board.devices[i];
		}
	CHECK(found != NULL);
	return (found);
}

static uint64_t
row_call(uint32_t operation, uint32_t argument)
{
	return (row()->calls[operation](row()->state, argument, 0, 0));
}

/* The level, or -1 where there is none to tell. */
static int
level(void)
{
	const uint64_t answer = row_call(SMLM_KINDS_OPERATION_Light_row_level, 0);

	CHECK((uint32_t)answer <= SMLM_KINDS_ERROR_Light_row_level_Empty);
	return ((uint32_t)answer == 0 ? (int)(answer >> 32) : -1);
}

static void
begin_row(void)
{
	row()->configure(row()->state, NULL, NULL, NULL, NULL, SMLM_KINDS_END_Light_row_release);
	CHECK(!pads[ROW].is_low && !pads[ROW].is_high);
	for (uint32_t i = 0; i < SMLM_PIN_COUNT(columns); i++)
		smlm_zephyr_pin_drive(columns[i], true);
}

static void
end_row(void)
{
	row()->reset(row()->state, SMLM_KINDS_END_Light_row_release);
	CHECK(!pads[ROW].is_low && !pads[ROW].is_high && !(watcher.is_on && watcher.pad == ROW));
}

static void
measure(uint64_t empties)
{
	pads[ROW].own = empties;
	row_call(SMLM_KINDS_OPERATION_Light_row_set, 1);
	CHECK(pads[ROW].is_high);
	row_call(SMLM_KINDS_OPERATION_Light_row_set, 0);
	row_call(SMLM_KINDS_OPERATION_Light_row_measure, 0);
}

/*
 * The level that a row which comes up after this time has, off by what the counter is: some
 * steps at the most, each half a level.
 */
static bool
is_level_of(int found, uint64_t empties)
{
	const int right = empties >= LIGHT_MOST ? 0 : 255 - (int)(255 * empties / LIGHT_MOST);

	return (found >= right - LEVELS_OFF && found <= right + LEVELS_OFF);
}

/*
 * Every brightness, from a row that is high at once to one that stays low, read when its time
 * is over or long after: the one that reads late is told no less light.
 */
static void
test_light(void)
{
	static const uint64_t empties[] = { 0, 1, 10, 30, 31, 46, 61, 92, 150, 700, 1500, 3000,
	    9800, 16500, 16600, 16700, 30000, 100000 };
	int last_level = 255;

	begin_row();
	CHECK(level() == -1);
	for (uint32_t i = 0; i < SMLM_PIN_COUNT(empties); i++)
		for (uint64_t late = 0; late < 300 * MS; late = late * 3 + 1 * MS)
			for (uint64_t phase = 0; phase < STEP; phase += STEP / 7) {
				int found;

				pass(phase);
				measure(empties[i] * US);
				pass(LIGHT_OVER + late);
				found = level();
				CHECK(is_level_of(found, empties[i] * US));
				CHECK(found <= last_level + LEVELS_OFF);
				last_level = found;
				CHECK(level() == -1 && pads[ROW].is_low);
				CHECK(!watcher.is_on && !wire_on);
				pass(2 * STEP);
			}
	/* It is told no sooner than it is known, and a set gives it up. */
	measure(9 * MS);
	pass(8 * MS);
	CHECK(level() == -1);
	pass(2 * MS);
	CHECK(is_level_of(level(), 9 * MS));
	measure(40 * MS);
	pass(16 * MS);
	CHECK(level() == -1);
	row_call(SMLM_KINDS_OPERATION_Light_row_set, 1);
	CHECK(pads[ROW].is_high);
	pass(20 * MS);
	CHECK(level() == -1);
	end_row();
}

/* The columns have to be high: with one that is low no light is seen. */
static void
test_column_low(void)
{
	begin_row();
	smlm_zephyr_pin_drive(columns[3], false);
	measure(1 * MS);
	pass(LIGHT_OVER);
	CHECK(level() == 0);
	end_row();
}

/*
 * Light beside pads that feel a finger, with handlers that are late: each level is right, no
 * finger is told that is none, and one that comes is told up to three rounds of the pads
 * later.
 */
static void
test_light_beside(void)
{
	for (uint32_t late = 0; late <= 1000; late += 500)
		for (uint64_t phase = 0; phase < 10 * MS; phase += 137 * US) {
			const uint64_t empties = phase * 7919 % (19 * MS);
			const uint32_t i = (uint32_t)(phase / US) % NAMES;

			begin_row();
			start();
			late_us = late;
			pass(phase);
			rings = 0;
			measure(empties);
			pass(LIGHT_OVER);
			CHECK(is_level_of(level(), empties));
			pass(50 * MS);
			CHECK(rings == 0);
			pads[names[i].pad].finger = FINGER * US;
			measure(empties);
			pass(LIGHT_OVER);
			CHECK(is_level_of(level(), empties));
			pass(32 * MS + late * US);
			CHECK(rings == 1 && down(i));
			end_row();
			stop();
		}
}

/* Light that is measured in every round of the rows leaves a finger time enough. */
static void
test_light_always(void)
{
	uint32_t worst = 0;

	for (uint32_t i = 0; i < NAMES; i++)
		for (uint64_t phase = 0; phase < 22 * MS; phase += 1234 * US) {
			uint32_t rounds = 0;

			begin_row();
			start();
			pass(phase);
			rings = 0;
			pads[names[i].pad].finger = FINGER * US;
			while (rings == 0) {
				pass(15 * MS);
				measure(2 * MS);
				pass(LIGHT_OVER);
				CHECK(is_level_of(level(), 2 * MS));
				CHECK(rounds++ < 10 && "a finger that is never felt");
			}
			CHECK(rings == 1 && down(i));
			worst = rounds > worst ? rounds : worst;
			end_row();
			stop();
		}
	CHECK(worst <= 4);
}

/* Each end leaves the other to its work, also light that nobody asks for. */
static void
test_light_and_ends(void)
{
	for (uint64_t phase = 0; phase < 10 * MS; phase += 333 * US) {
		begin_row();
		start();
		pass(phase);
		measure(4 * MS);
		pass(phase / 3);
		stop();
		pass(LIGHT_OVER);
		CHECK(is_level_of(level(), 4 * MS));
		start();
		measure(4 * MS);
		end_row();
		rings = 0;
		pads[names[0].pad].finger = FINGER * US;
		pass(40 * MS);
		CHECK(rings == 1 && down(0));
		pads[names[0].pad].finger = 0;
		begin_row();
		measure(40 * MS);
		pass(60 * MS);
		CHECK(rings == 2 && !down(0));
		CHECK(level() == 0);
		end_row();
		stop();
	}
}

/* The row is the output's pad, so a program has one of the two, and all else beside it. */
static void
test_row_holders(void)
{
	const uint32_t light = SMLM_KINDS_KIND_Light_row;
	smlm_unit_t unit = { 0 };
	char line[256];

	CHECK(strcmp(row()->name, "ROW1") == 0 && smlm_number_of(row()->state) == ROW);
	CHECK(smlm_board.units[row()->unit].pin_count == 1 &&
	    smlm_board.units[row()->unit].pins[0] == ROW);
	CHECK(smlm_load_two(&unit, light, "ROW1", SMLM_KINDS_KIND_Pin_output, "ROW1", line,
	    sizeof(line)) == SMLM_ERR_CATALOG);
	CHECK(smlm_load_two(&unit, light, "ROW1", SMLM_KINDS_KIND_Pin_output, "ROW2", line,
	    sizeof(line)) == SMLM_OK);
	CHECK(smlm_load_two(&unit, light, "ROW1", SMLM_KINDS_KIND_Touch_pad, "LOGO", line,
	    sizeof(line)) == SMLM_OK);
	CHECK(smlm_load_two(&unit, light, "ROW1", SMLM_KINDS_KIND_Analog_input, "P0", line,
	    sizeof(line)) == SMLM_OK);
	CHECK(smlm_load_two(&unit, light, "ROW1", SMLM_KINDS_KIND_Samples_input, "MICROPHONE",
	    line, sizeof(line)) == SMLM_OK);
}

/* What each pad may have beside it: everything that is on no pad of its own. */
static void
test_holders(void)
{
	static const uint32_t digital[] = { SMLM_KINDS_KIND_Pin_output, SMLM_KINDS_KIND_Pin_input,
	    SMLM_KINDS_KIND_Pwm_output, SMLM_KINDS_KIND_Analog_input };
	static const char *const rings_at[] = { "P0", "P1", "P2" };
	const uint32_t touch = SMLM_KINDS_KIND_Touch_pad;
	smlm_unit_t unit = { 0 };
	char line[256];

	for (uint32_t i = 0; i < NAMES; i++) {
		for (uint32_t k = 0; k < SMLM_PIN_COUNT(rings_at); k++)
			for (uint32_t of = 0; of < SMLM_PIN_COUNT(digital); of++) {
				const bool is_same = i == k + 1;

				CHECK(smlm_load_two(&unit, touch, names[i].name, digital[of],
				    rings_at[k], line, sizeof(line)) ==
				    (is_same ? SMLM_ERR_CATALOG : SMLM_OK));
				CHECK(!is_same || (strstr(line, names[i].name) != NULL &&
				    strstr(line, rings_at[k]) != NULL));
			}
		for (uint32_t k = i + 1; k < NAMES; k++)
			CHECK(smlm_load_two(&unit, touch, names[i].name, touch, names[k].name,
			    line, sizeof(line)) == SMLM_OK);
		CHECK(smlm_load_two(&unit, touch, names[i].name, SMLM_KINDS_KIND_Samples_input,
		    "MICROPHONE", line, sizeof(line)) == SMLM_OK);
		CHECK(smlm_load_two(&unit, touch, names[i].name, SMLM_KINDS_KIND_Pwm_output,
		    "SPEAKER", line, sizeof(line)) == SMLM_OK);
	}
}

int
main(void)
{
	clock_now = 1000 * MS;
	counter.start = counter.stop = NEVER;
	for (uint32_t i = 0; i < SMLM_ZEPHYR_PADS; i++)
		pads[i].let_go = 0;
	CHECK(fake_touch_init() == 0);
	test_table();
	test_touch();
	test_late();
	test_any_finger();
	test_held();
	test_end_beside();
	test_cost();
	test_holders();
	test_light();
	test_column_low();
	test_light_beside();
	test_light_always();
	test_light_and_ends();
	test_row_holders();
	return (0);
}
