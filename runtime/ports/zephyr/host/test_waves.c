/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit's waves, from the board's table through the drivers and the glue, over a
 * model of the chip's PWM units: which periods each pad then has, and what a pad is that
 * makes no wave.  The model has what the specification says of a unit: it reads a value
 * at a period's beginning, it stops at a period's end and tells of it, a pad that it is
 * given is its own while it runs, and nothing but that value and that pad may be written
 * meanwhile.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "fake_waves.h"
#include "load_two.h"
#include "pins.h"
#include "pwm.h"
#include "smlm_zephyr.h"

enum {
	STEPS_A_US = 16,
	US = 1000,
	MS = 1000 * US,
	PERIODS = 256,
	/* What the handler takes to come, in steps: 5 us. */
	LATE = 80,
	P0 = 2, P1 = 3, P2 = 4, SPEAKER = 0,
	HIGH_FIRST = 0x8000,
};

typedef enum pin { FREE, LOW, HIGH, INPUT } pin_t;

/* A whole period of a wave on a pad, in steps. */
typedef struct period {
	uint32_t	pad, period, high;
	uint64_t	began;
} period_t;

NRF_PWM_Type fake_units[FAKE_UNITS];
static struct {
	fake_isr_t	*isr;
	const void	*which;
} handlers[FAKE_UNITS];
static bool masked;
/* Whether time goes on while the thread writes, so that the handler can come in between. */
static bool is_slow;
static void	step(void);
static uint64_t steps;
static uint64_t due[FAKE_UNITS];	/* when the handler comes */
static pin_t pins[SMLM_ZEPHYR_PADS];
static period_t periods[PERIODS];
static uint32_t period_count;
/* What was written to the units and to the pins. */
static uint32_t writes, pin_writes;

static void
wrote(void)
{
	writes++;
	if (is_slow)
		step();
}

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ------------------------------------------------------------------------ the units */

void
fake_connect(uint32_t number, fake_isr_t *isr, const void *which)
{
	handlers[number].isr = isr;
	handlers[number].which = which;
}

void
irq_enable(uint32_t number)
{
	CHECK(handlers[number].isr != NULL);
}

uint32_t
irq_lock(void)
{
	const bool before = masked;

	masked = true;
	return (before);
}

void
irq_unlock(uint32_t before)
{
	masked = before != 0;
}

void
nrf_pwm_enable(NRF_PWM_Type *pwm)
{
	wrote();
	pwm->enabled = true;
}

void
nrf_pwm_disable(NRF_PWM_Type *pwm)
{
	CHECK(!pwm->runs && "a unit turned off under a wave");
	wrote();
	pwm->enabled = false;
}

void
nrf_pwm_pins_set(NRF_PWM_Type *pwm, const uint32_t pads[NRF_PWM_CHANNEL_COUNT])
{
	CHECK(!pwm->runs && !pwm->enabled && "a pad given to a unit that is on");
	for (uint32_t i = 1; i < NRF_PWM_CHANNEL_COUNT; i++)
		CHECK(pads[i] == NRF_PWM_PIN_NOT_CONNECTED);
	wrote();
	pwm->pad = pads[0];
}

void
nrf_pwm_pin_set(NRF_PWM_Type *pwm, uint8_t channel, uint32_t pad)
{
	CHECK(channel == 0 && pad == NRF_PWM_PIN_NOT_CONNECTED);
	wrote();
	pwm->pad = pad;
}

void
nrf_pwm_configure(NRF_PWM_Type *pwm, nrf_pwm_clk_t clock, uint32_t mode, uint16_t top)
{
	CHECK(!pwm->runs && "a period written under a wave");
	CHECK(mode == NRF_PWM_MODE_UP && clock <= 7 && top >= 3 && top <= 32767);
	wrote();
	pwm->divider = clock;
	pwm->top = top;
}

void
nrf_pwm_decoder_set(NRF_PWM_Type *pwm, uint32_t load, uint32_t step)
{
	CHECK(!pwm->runs && load == NRF_PWM_LOAD_COMMON && step == NRF_PWM_STEP_AUTO);
}

void
nrf_pwm_loop_set(NRF_PWM_Type *pwm, uint16_t times)
{
	CHECK(!pwm->runs && times == 0);
}

void
nrf_pwm_sequence_set(NRF_PWM_Type *pwm, uint8_t which,
    const nrf_pwm_sequence_t *sequence)
{
	CHECK(!pwm->runs && which == 0 && sequence->length == 1 &&
	    sequence->repeats == 0 && sequence->end_delay == 0);
	pwm->next = sequence->values.p_common;
}

void
nrf_pwm_shorts_set(NRF_PWM_Type *pwm, uint32_t mask)
{
	CHECK(!pwm->runs && mask == 0);
}

void
nrf_pwm_int_set(NRF_PWM_Type *pwm, uint32_t mask)
{
	pwm->interrupts = mask;
}

void
nrf_pwm_event_clear(NRF_PWM_Type *pwm, nrf_pwm_event_t event)
{
	(void)event;
	pwm->stopped = false;
}

bool
nrf_pwm_event_check(const NRF_PWM_Type *pwm, nrf_pwm_event_t event)
{
	(void)event;
	return (pwm->stopped);
}

static void
begin_period(NRF_PWM_Type *pwm, uint64_t at)
{
	if (pwm->asked)
		pwm->value = *pwm->next;
	pwm->asked = false;
	pwm->began = at;
}

void
nrf_pwm_task_trigger(NRF_PWM_Type *pwm, nrf_pwm_task_t task)
{
	CHECK(pwm->enabled);
	wrote();
	if (task == NRF_PWM_TASK_STOP) {
		if (pwm->runs)
			pwm->stops = true;
		else
			pwm->stopped = true;
		return;
	}
	pwm->asked = true;
	if (pwm->runs)
		return;
	CHECK(pins[pwm->pad] == LOW && "a pad that is no low output as its wave begins");
	pwm->runs = true;
	pwm->stops = false;
	begin_period(pwm, steps);
}

/* The steps of the running period for which the pad is high. */
static uint32_t
high_of(const NRF_PWM_Type *pwm)
{
	const uint32_t count = pwm->value & (HIGH_FIRST - 1u);
	const uint32_t first = count < pwm->top ? count : pwm->top;

	return (((pwm->value & HIGH_FIRST) != 0 ? first : pwm->top - first) <<
	    pwm->divider);
}

/* One step of every unit's time. */
static void
turn(uint32_t n)
{
	NRF_PWM_Type *const pwm = &fake_units[n];
	const uint32_t length = pwm->top << pwm->divider;

	if (pwm->runs && steps - pwm->began == length) {
		if (pwm->pad != NRF_PWM_PIN_NOT_CONNECTED) {
			CHECK(period_count < PERIODS);
			periods[period_count++] = (period_t){ pwm->pad, length,
			    high_of(pwm), pwm->began };
		}
		if (pwm->stops) {
			pwm->runs = false;
			pwm->stopped = true;
			due[n] = steps + LATE;
		} else {
			begin_period(pwm, steps);
		}
	}
	if (pwm->stopped && steps >= due[n] && !masked &&
	    (pwm->interrupts & NRF_PWM_INT_STOPPED_MASK) != 0)
		handlers[n].isr(handlers[n].which);
}

static void
step(void)
{
	steps++;
	for (uint32_t n = 0; n < FAKE_UNITS; n++)
		turn(n);
}

static void
pass(uint32_t ns)
{
	const uint64_t until = steps + (uint64_t)ns * STEPS_A_US / US;

	while (steps < until)
		step();
}

/* Whether a unit has the pad now. */
static bool
is_waving(uint32_t pad)
{
	for (uint32_t n = 0; n < FAKE_UNITS; n++)
		if (fake_units[n].runs && fake_units[n].pad == pad)
			return (true);
	return (false);
}

/* ------------------------------------------------------------------------- the pins */

void
smlm_zephyr_pin_release(uint32_t pin)
{
	pin_writes++;
	pins[pin] = FREE;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	pin_writes++;
	if (is_slow)
		step();
	pins[pin] = high ? HIGH : LOW;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)up;
	(void)down;
	pins[pin] = INPUT;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	return (pins[pin] == HIGH);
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

void
smlm_zephyr_doorbell_ring(void)
{
}

/* The clock of the table's other drivers, which none of these cases asks anything of. */
const uint32_t smlm_zephyr_tick_hz = 32768;

uint64_t
smlm_zephyr_now(void)
{
	return (0);
}

/* ------------------------------------------------------------------------ the cases */

static const smlm_device_t *
entry(uint32_t kind, const char *name, uint32_t end)
{
	const smlm_device_t *device = smlm_board.devices;

	while (device->kind != &smlm_kinds_table[kind] ||
	    strcmp(device->name, name) != 0)
		CHECK(++device < smlm_board.devices + smlm_board.device_count);
	device->configure(device->state, NULL, NULL, NULL, NULL, end);
	return (device);
}

static const smlm_device_t *
wave_entry(const char *name)
{
	return (entry(SMLM_KINDS_KIND_Pwm_output, name,
	    SMLM_KINDS_END_Pwm_output_release));
}

static uint64_t
set(const smlm_device_t *out, uint32_t period, uint32_t high)
{
	return (out->calls[SMLM_KINDS_OPERATION_Pwm_output_set](out->state, period,
	    high, 0));
}

static void
end(const smlm_device_t *out, uint32_t policy)
{
	out->reset(out->state, policy);
}

/* Every unit still, and nothing seen yet. */
static void
rest(void)
{
	pass(300 * MS);
	for (uint32_t n = 0; n < FAKE_UNITS; n++)
		CHECK(!fake_units[n].runs && !fake_units[n].enabled);
	period_count = 0;
}

static bool
was(uint32_t i, uint32_t pad, uint32_t ns, uint32_t high_ns)
{
	return (i < period_count && periods[i].pad == pad &&
	    periods[i].period == ns / US * STEPS_A_US &&
	    periods[i].high == high_ns / US * STEPS_A_US);
}

static void
test_table(void)
{
	static const struct {
		const char	*name;
		uint32_t	 pad, unit;
	} waves[] = { { "P0", P0, 0 }, { "P1", P1, 1 }, { "P2", P2, 2 },
	    { "SPEAKER", SPEAKER, 2 } };
	uint32_t count = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		count += smlm_board.devices[i].kind ==
		    &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output];
	CHECK(count == ARRAY_SIZE(waves));
	for (uint32_t i = 0; i < ARRAY_SIZE(waves); i++) {
		const smlm_device_t *out = wave_entry(waves[i].name);

		rest();
		CHECK(pins[waves[i].pad] == FREE);
		CHECK(set(out, 1 * MS, 250 * US) == 0);
		pass(3 * MS);
		CHECK(period_count == 3 && was(0, waves[i].pad, 1 * MS, 250 * US) &&
		    was(2, waves[i].pad, 1 * MS, 250 * US));
		CHECK(fake_units[waves[i].unit].runs);
		end(out, SMLM_KINDS_END_Pwm_output_release);
	}
	rest();
}

/* Every refusal of the kind, each of which leaves the wave as it was. */
static void
test_range(void)
{
	static const int32_t refused[][2] = { { 1 * MS, -1 }, { 1 * MS, 1 * MS + 1 },
	    { -1, 0 }, { 0, 0 }, { 999, 0 }, { 262136001, 0 }, { 1 * MS, 1 },
	    { 1 * MS, 1 * MS - 1 } };
	const smlm_device_t *out = wave_entry("P0");

	CHECK(set(out, 1 * MS, 250 * US) == 0);
	for (size_t i = 0; i < ARRAY_SIZE(refused); i++)
		CHECK(set(out, (uint32_t)refused[i][0], (uint32_t)refused[i][1]) ==
		    SMLM_KINDS_ERROR_Pwm_output_set_Range);
	pass(10 * MS);
	CHECK(period_count == 10);
	for (uint32_t i = 0; i < 10; i++)
		CHECK(was(i, P0, 1 * MS, 250 * US));
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();
}

/* A new high time, 0 and the whole period among them, keeps the beat and costs one write. */
static void
test_high(void)
{
	static const uint32_t high[] = { 100 * US, 0, 0, 1 * MS, 400 * US, 0, 900 * US };
	const smlm_device_t *out = wave_entry("SPEAKER");
	uint64_t began;

	CHECK(set(out, 1 * MS, 500 * US) == 0);
	began = steps;
	for (size_t i = 0; i < ARRAY_SIZE(high); i++) {
		pass(300 * US);
		CHECK(set(out, 1 * MS, 700 * US) == 0);
		pass(300 * US);
		writes = pin_writes = 0;
		CHECK(set(out, 1 * MS, high[i]) == 0);
		CHECK(writes == 1 && pin_writes == 0);
		pass(400 * US);
	}
	pass(1 * MS);
	CHECK(was(0, SPEAKER, 1 * MS, 500 * US));
	for (uint32_t i = 0; i < ARRAY_SIZE(high); i++) {
		CHECK(was(i + 1, SPEAKER, 1 * MS, high[i]));
		CHECK(periods[i + 1].began == began + (i + 1) * 1000u * STEPS_A_US);
	}
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();
}

/* The two levels at the longest period, whose count is the counter's greatest. */
static void
test_levels_of_the_longest(void)
{
	const smlm_device_t *out = wave_entry("P0");

	CHECK(set(out, 262136 * US, 131 * MS) == 0);
	for (uint32_t high = 0; high < 2; high++) {
		CHECK(set(out, 262136 * US, high * 262136 * US) == 0);
		pass(262136 * US);
		pass(262136 * US);
		CHECK(was(period_count - 1, P0, 262136 * US, high * 262136 * US));
	}
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();
}

/* Each divider of the unit's clock, and the two numbers of its counter at the ends. */
static void
test_dividers(void)
{
	static const uint32_t made[] = { 1 * US, 2047 * US, 2048 * US, 20 * MS, 262136 * US };
	const smlm_device_t *out = wave_entry("P1");

	for (size_t i = 0; i < ARRAY_SIZE(made); i++) {
		CHECK(set(out, made[i], made[i] / 2 / US * US + (i == 0 ? 500 : 0)) == 0);
		pass(made[i]);
		CHECK(period_count > 0 && periods[period_count - 1].pad == P1);
		CHECK(periods[period_count - 1].period == made[i] / US * STEPS_A_US);
		end(out, SMLM_KINDS_END_Pwm_output_release);
		rest();
	}
}

/*
 * A new period, wherever in the old one it is asked for: the old wave ends whole, the new
 * one begins as soon as the handler has come, and of several calls the last one counts.
 */
static void
test_period(void)
{
	const smlm_device_t *out = wave_entry("P0");

	for (uint32_t at = 0; at <= 20; at++) {
		uint32_t i = 0;

		CHECK(set(out, 20 * MS, 1500 * US) == 0);
		pass(20 * MS + at * MS);
		CHECK(set(out, 5 * MS, 1 * MS) == 0);
		CHECK(set(out, 5 * MS, 5 * MS) == 0);
		CHECK(set(out, 2 * MS, 0) == 0);
		CHECK(set(out, 2 * MS, 700 * US) == 0);
		pass(30 * MS);
		while (was(i, P0, 20 * MS, 1500 * US))
			i++;
		CHECK(i == 2 || (i == 3 && at == 20));
		CHECK(periods[i].began - periods[i - 1].began ==
		    20000u * STEPS_A_US + LATE);
		for (; i < period_count; i++)
			CHECK(was(i, P0, 2 * MS, 700 * US));
		end(out, SMLM_KINDS_END_Pwm_output_release);
		rest();
	}
}

/* Two waves with no time between the calls: the first has one whole period. */
static void
test_back_to_back(void)
{
	const smlm_device_t *out = wave_entry("P0");

	CHECK(set(out, 20 * MS, 1500 * US) == 0);
	CHECK(set(out, 2 * MS, 1 * MS) == 0);
	pass(23 * MS);
	CHECK(period_count == 2 && was(0, P0, 20 * MS, 1500 * US) &&
	    was(1, P0, 2 * MS, 1 * MS));
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();
}

/*
 * The handler comes at each step of a call that gives a new period, and of one that ends the
 * wave.  The new wave goes on from its first period without a gap, and an end leaves none.
 */
static void
test_handler_within(void)
{
	for (uint32_t at = 0; at < 24; at++)
		for (uint32_t ends = 0; ends < 2; ends++) {
			const smlm_device_t *out = wave_entry("P0");
			uint32_t first;

			CHECK(set(out, 1 * MS, 500 * US) == 0);
			CHECK(set(out, 2 * MS, 500 * US) == 0);
			pass(1 * MS + (LATE - 12) * US / STEPS_A_US);
			for (uint32_t i = 0; i < at; i++)
				step();
			is_slow = true;
			if (ends != 0)
				end(out, SMLM_KINDS_END_Pwm_output_low);
			else
				CHECK(set(out, 3 * MS, 500 * US) == 0);
			is_slow = false;
			if (ends != 0) {
				CHECK(!is_waving(P0) && pins[P0] == LOW);
				pass(9 * MS);
				CHECK(period_count == 1 && !fake_units[0].runs);
				rest();
				continue;
			}
			pass(12 * MS);
			for (first = 1; !was(first, P0, 3 * MS, 500 * US); first++)
				CHECK(first < period_count && first < 2);
			CHECK(period_count >= first + 3);
			for (uint32_t i = first + 1; i < period_count; i++)
				CHECK(periods[i].began - periods[i - 1].began ==
				    3000u * STEPS_A_US && "a wave with a gap");
			end(out, SMLM_KINDS_END_Pwm_output_release);
			rest();
		}
}

/* A level while a wave runs out is what the pad then has, and the next wave is whole. */
static void
test_level_behind(void)
{
	const smlm_device_t *out = wave_entry("P0");

	for (uint32_t high = 0; high < 2; high++) {
		CHECK(set(out, 5 * MS, 1 * MS) == 0);
		pass(6 * MS);
		CHECK(set(out, 2 * MS, 1 * MS) == 0);
		CHECK(set(out, 2 * MS, high * 2 * MS) == 0);
		pass(3 * MS);
		CHECK(is_waving(P0));
		pass(10 * MS);
		CHECK(period_count == 2 && was(1, P0, 5 * MS, 1 * MS));
		CHECK(!is_waving(P0) && pins[P0] == (high != 0 ? HIGH : LOW));
		/* From a level of the pad's own, at once. */
		CHECK(set(out, 2 * MS, 1 * MS) == 0);
		pass(2 * MS);
		CHECK(was(2, P0, 2 * MS, 1 * MS));
		end(out, SMLM_KINDS_END_Pwm_output_release);
		rest();
	}
	/* Before any wave: no unit is asked. */
	writes = 0;
	CHECK(set(out, 1 * MS, 1 * MS) == 0);
	CHECK(pins[P0] == HIGH && writes == 0);
	CHECK(set(out, 1 * MS, 0) == 0);
	CHECK(pins[P0] == LOW && writes == 0);
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();
}

/*
 * Each end, from a wave, from one under a level, and with a start still to come: the pad is
 * what the policy says at once, and the unit runs out its period without it.  The next
 * holder's wave waits for that, also where it is the last one's, and its level does not.
 */
static void
test_ends(void)
{
	static const struct {
		uint32_t	policy;
		pin_t		pad;
	} ends[] = { { SMLM_KINDS_END_Pwm_output_release, FREE },
	    { SMLM_KINDS_END_Pwm_output_low, LOW },
	    { SMLM_KINDS_END_Pwm_output_high, HIGH } };
	const smlm_device_t *out;

	for (uint32_t from = 0; from < 3; from++)
		for (uint32_t i = 0; i < ARRAY_SIZE(ends); i++) {
			out = wave_entry("SPEAKER");
			CHECK(set(out, 5 * MS, 1 * MS) == 0);
			pass(6 * MS);
			if (from > 0)
				CHECK(set(out, from == 1 ? 5 * MS : 2 * MS,
				    from == 1 ? 5 * MS : 1 * MS) == 0);
			pass(1 * MS);
			end(out, ends[i].policy);
			CHECK(!is_waving(SPEAKER) && pins[SPEAKER] == ends[i].pad);
			CHECK(fake_units[2].runs);
			pass(1 * MS);
			if (i == 0)
				out = wave_entry("SPEAKER");
			CHECK(set(out, 3 * MS, 1 * MS) == 0);
			CHECK(!is_waving(SPEAKER) && pins[SPEAKER] == LOW);
			pass(10 * MS);
			CHECK(period_count == 3 && was(1, SPEAKER, 3 * MS, 1 * MS) &&
			    periods[1].began - periods[0].began ==
			    10000u * STEPS_A_US + LATE);
			end(out, SMLM_KINDS_END_Pwm_output_release);
			rest();
			CHECK(pins[SPEAKER] == FREE);
			out = wave_entry("SPEAKER");
			CHECK(set(out, 5 * MS, 1 * MS) == 0);
			pass(1 * MS);
			end(out, ends[i].policy);
			CHECK(set(out, 5 * MS, 1 * MS) == 0);
			pass(10 * MS);
			CHECK(period_count == 1 && was(0, SPEAKER, 5 * MS, 1 * MS));
			end(out, ends[i].policy);
			CHECK(set(out, 5 * MS, 0) == 0 && pins[SPEAKER] == LOW);
			rest();
			CHECK(pins[SPEAKER] == LOW);
			end(out, SMLM_KINDS_END_Pwm_output_release);
		}
	out = wave_entry("SPEAKER");
	CHECK(set(out, 5 * MS, 1 * MS) == 0);
	end(out, SMLM_KINDS_END_Pwm_output_hold);
	pass(50 * MS);
	CHECK(period_count == 10 && was(9, SPEAKER, 5 * MS, 1 * MS));
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();
}

/* A ring is a plain pin while its unit makes a wave elsewhere, and before and behind one. */
static void
test_plain(void)
{
	const smlm_device_t *out = wave_entry("SPEAKER");
	const smlm_device_t *pin = entry(SMLM_KINDS_KIND_Pin_output, "P2",
	    SMLM_KINDS_END_Pin_output_release);

	CHECK(set(out, 1 * MS, 500 * US) == 0);
	for (uint32_t i = 0; i < 10; i++) {
		CHECK(pin->calls[SMLM_KINDS_OPERATION_Pin_output_set](pin->state,
		    i % 2, 0, 0) == 0);
		CHECK(!is_waving(P2) && pins[P2] == (i % 2 != 0 ? HIGH : LOW));
		pass(3 * US);
	}
	pass(5 * MS);
	CHECK(!is_waving(P2) && is_waving(SPEAKER));
	for (uint32_t i = 0; i < period_count; i++)
		CHECK(was(i, SPEAKER, 1 * MS, 500 * US));
	pin->reset(pin->state, SMLM_KINDS_END_Pin_output_release);
	end(out, SMLM_KINDS_END_Pwm_output_release);
	rest();

	out = wave_entry("P2");
	CHECK(set(out, 20 * MS, 10 * MS) == 0);
	end(out, SMLM_KINDS_END_Pwm_output_release);
	(void)entry(SMLM_KINDS_KIND_Pin_output, "P2", SMLM_KINDS_END_Pin_output_release);
	pass(1 * MS);
	CHECK(!is_waving(P2));
	rest();
}

/* Three waves at once, each with its own period, and not two of one unit or one pad. */
static void
test_at_once(void)
{
	static const char *const names[] = { "P0", "P1", "P2", "SPEAKER" };
	const uint32_t pwm = SMLM_KINDS_KIND_Pwm_output;
	const uint32_t pin = SMLM_KINDS_KIND_Pin_output;
	const smlm_device_t *servo = wave_entry("P0"), *lamp = wave_entry("P1");
	const smlm_device_t *speaker = wave_entry("SPEAKER");
	uint32_t seen[3] = { 0 };
	char line[256];
	smlm_unit_t unit = { 0 };

	CHECK(set(servo, 20 * MS, 1500 * US) == 0);
	CHECK(set(lamp, 1 * MS, 100 * US) == 0);
	CHECK(set(speaker, 2 * MS, 1 * MS) == 0);
	pass(40 * MS);
	for (uint32_t i = 0; i < period_count; i++) {
		seen[0] += was(i, P0, 20 * MS, 1500 * US);
		seen[1] += was(i, P1, 1 * MS, 100 * US);
		seen[2] += was(i, SPEAKER, 2 * MS, 1 * MS);
	}
	CHECK(seen[0] == 2 && seen[1] == 40 && seen[2] == 20 && period_count == 62);
	end(servo, SMLM_KINDS_END_Pwm_output_release);
	end(lamp, SMLM_KINDS_END_Pwm_output_release);
	end(speaker, SMLM_KINDS_END_Pwm_output_release);
	rest();

	for (uint32_t i = 0; i < ARRAY_SIZE(names); i++)
		for (uint32_t k = i + 1; k < ARRAY_SIZE(names); k++)
			CHECK(smlm_load_two(&unit, pwm, names[i], pwm, names[k], line,
			    sizeof(line)) == (i == 2 ? SMLM_ERR_CATALOG : SMLM_OK));
	CHECK(smlm_load_two(&unit, pwm, "P2", pwm, "SPEAKER", line, sizeof(line)) ==
	    SMLM_ERR_CATALOG);
	CHECK(strcmp(line, "lamp: blue = \"SPEAKER\": SPEAKER shares a part of the chip "
	    "with P2, which this app itself uses (red)") == 0);
	CHECK(smlm_load_two(&unit, pwm, "P0", pin, "P0", line, sizeof(line)) ==
	    SMLM_ERR_CATALOG);
	CHECK(smlm_load_two(&unit, pin, "P2", pwm, "SPEAKER", line, sizeof(line)) ==
	    SMLM_OK);
}

int
main(void)
{
	CHECK(fake_waves_init() == 0);
	test_table();
	test_range();
	test_high();
	test_levels_of_the_longest();
	test_dividers();
	test_period();
	test_back_to_back();
	test_handler_within();
	test_level_behind();
	test_ends();
	test_plain();
	test_at_once();
	return (0);
}
