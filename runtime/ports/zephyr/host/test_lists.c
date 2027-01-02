/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The sounds of the micro:bit's speaker, from the board's table through the driver of sound
 * and the glue, over a model of the chip's PWM units that play lists: which periods the pad
 * then has, and when it has none.
 *
 * The model has what the specification says of a unit.  It loads a value as a period begins
 * and holds it for the periods that its list states.  A list ends as its last value begins;
 * the unit goes from one list to the other for as many rounds as it was told, and stops at
 * the end of a period.  A shortcut does its task as its event comes.  The model ends the test
 * where a list is played that nobody gave, where one is written that the unit still reads,
 * and where the unit reads memory that the port calls free.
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
#include "speaker.h"

/* The speaker's pad and unit and the form of a sound there, apart from the code's figures. */
enum { PAD = 0, UNIT = 2, COUNTS = 500, PERIODS = 2, RUN = 128, BLOCK = 512 };
enum { HIGH_FIRST = 0x8000, LOW_LEVEL = -32768 };
enum { FINISH = SMLM_KINDS_END_Samples_output_finish, CUT = SMLM_KINDS_END_Samples_output_cut };

/* A tick is 50 steps of the unit's clock, so a period of a list has ten. */
enum { STEPS_A_TICK = 50, TICKS = COUNTS / STEPS_A_TICK, RUN_TICKS = RUN * PERIODS * TICKS };
enum { HEARD_MOST = 1 << 16 };
/* As many values of a list as a stop that was asked for as it began lets be heard. */
enum { AT_ONCE = 4 };
static uint32_t again_most = AT_ONCE;

typedef enum pin { FREE, LOW, HIGH, INPUT } pin_t;

typedef struct model {
	/* What was written. */
	bool			 enabled;
	uint32_t		 pad, divider, top, rounds, shorts, interrupts;
	nrf_pwm_sequence_t	 lists[2];
	/* What the lists held as they were given, and whether each waits to be played. */
	uint16_t		 given[2][RUN];
	bool			 waits[2];
	/* The events, by their numbers. */
	bool			 events[3];
	/* What it does. */
	bool			 runs, stops;
	int32_t			 asked;		/* the list that begins next, or -1 */
	uint32_t		 list, next, repeats, rounds_left;
	uint16_t		 value;
	uint64_t		 began;
} model_t;

NRF_PWM_Type fake_units[FAKE_UNITS];
static model_t models[FAKE_UNITS];
static struct {
	fake_isr_t	*isr;
	const void	*which;
	bool		 enabled;
	uint64_t	 since;		/* when it was last quiet */
} handlers[FAKE_UNITS];
static bool masked, in_a_handler;

static uint64_t ticks;
/* The ticks that an access to a register takes, and that a handler takes to come. */
static uint32_t slow, late;
/* The access that is held up by itself, counted down to, and for how many ticks. */
static uint32_t held_access, held_ticks;
/* No more than so many rounds are in the unit's count, for a test that sees their end. */
static uint32_t rounds_most;

static pin_t pins[SMLM_ZEPHYR_PADS];

/* The periods on the speaker's pad: the counts of each that were high, and its beginning. */
static struct {
	uint32_t	high;
	uint64_t	at;
} heard[HEARD_MOST];
static uint32_t heard_count, rings;

static smlm_samples_output_t place;
static const smlm_device_t *speaker;

static void	tick(void);

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static const char *running;

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "FAIL %s: line %d: %s\n", running, line, text);
	exit(1);
}

/* ------------------------------------------------------------------------ the units */

static model_t *
model_of(const NRF_PWM_Type *pwm)
{
	return (&models[pwm - fake_units]);
}

static model_t *
touch(const NRF_PWM_Type *pwm)
{
	const bool is_held = held_access > 0 && --held_access == 0;
	const uint32_t count = slow + (is_held ? held_ticks : 0);

	for (uint32_t i = 0; i < count; i++)
		tick();
	return (model_of(pwm));
}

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
	handlers[number].enabled = true;
}

void
irq_disable(uint32_t number)
{
	handlers[number].enabled = false;
}

bool
irq_is_enabled(uint32_t number)
{
	return (handlers[number].enabled);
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
	touch(pwm)->enabled = true;
}

void
nrf_pwm_disable(NRF_PWM_Type *pwm)
{
	model_t *const m = touch(pwm);

	CHECK(!m->runs && "a unit turned off as it plays");
	m->enabled = false;
}

void
nrf_pwm_pins_set(NRF_PWM_Type *pwm, const uint32_t pads[NRF_PWM_CHANNEL_COUNT])
{
	model_t *const m = touch(pwm);

	CHECK(!m->enabled && "a pad given to a unit that is on");
	for (uint32_t i = 1; i < NRF_PWM_CHANNEL_COUNT; i++)
		CHECK(pads[i] == NRF_PWM_PIN_NOT_CONNECTED);
	m->pad = pads[0];
}

void
nrf_pwm_pin_set(NRF_PWM_Type *pwm, uint8_t channel, uint32_t pad)
{
	CHECK(channel == 0);
	touch(pwm)->pad = pad;
}

void
nrf_pwm_configure(NRF_PWM_Type *pwm, nrf_pwm_clk_t clock, uint32_t mode, uint16_t top)
{
	model_t *const m = touch(pwm);

	CHECK(!m->runs && mode == NRF_PWM_MODE_UP && top >= 3);
	m->divider = clock;
	m->top = top;
}

void
nrf_pwm_decoder_set(NRF_PWM_Type *pwm, uint32_t load, uint32_t step)
{
	CHECK(!touch(pwm)->runs && load == NRF_PWM_LOAD_COMMON && step == NRF_PWM_STEP_AUTO);
}

void
nrf_pwm_loop_set(NRF_PWM_Type *pwm, uint16_t times)
{
	model_t *const m = touch(pwm);

	CHECK(!m->runs);
	m->rounds = times;
}

void
nrf_pwm_sequence_set(NRF_PWM_Type *pwm, uint8_t which, const nrf_pwm_sequence_t *sequence)
{
	model_t *const m = touch(pwm);
	const bool reads = m->runs && m->list == which && m->next < m->lists[which].length;

	CHECK(which < 2 && !reads && "a list given over the one that plays");
	CHECK((!m->waits[which] || again_most == RUN) && "a list given over one that waits");
	CHECK(sequence->length == 1 || sequence->length == RUN);
	m->lists[which] = *sequence;
	memcpy(m->given[which], sequence->values.p_common,
	    sequence->length * sizeof(uint16_t));
	m->waits[which] = true;
}

void
nrf_pwm_shorts_set(NRF_PWM_Type *pwm, uint32_t mask)
{
	touch(pwm)->shorts = mask;
}

void
nrf_pwm_int_set(NRF_PWM_Type *pwm, uint32_t mask)
{
	touch(pwm)->interrupts |= mask;
}

void
nrf_pwm_int_disable(NRF_PWM_Type *pwm, uint32_t mask)
{
	touch(pwm)->interrupts &= ~mask;
}

void
nrf_pwm_event_clear(NRF_PWM_Type *pwm, nrf_pwm_event_t event)
{
	touch(pwm)->events[event] = false;
}

bool
nrf_pwm_event_check(const NRF_PWM_Type *pwm, nrf_pwm_event_t event)
{
	return (touch(pwm)->events[event]);
}

/* The last value of a list has begun, and with the last round's the count of them ends. */
static void
end_list(model_t *m)
{
	static const uint32_t stops[2] = { NRF_PWM_SHORT_SEQEND0_STOP_MASK,
		NRF_PWM_SHORT_SEQEND1_STOP_MASK };

	m->events[m->list == 0 ? NRF_PWM_EVENT_SEQEND0 : NRF_PWM_EVENT_SEQEND1] = true;
	m->stops = m->stops || (m->shorts & stops[m->list]) != 0;
	if (m->list == 0 || m->rounds_left == 0 || --m->rounds_left > 0)
		return;
	if ((m->shorts & NRF_PWM_SHORT_LOOPSDONE_SEQSTART0_MASK) != 0) {
		CHECK(!m->stops && "a stop and a start by one event");
		m->asked = 0;
	}
}

static void
load(model_t *m)
{
	const nrf_pwm_sequence_t *const list = &m->lists[m->list];
	const uint16_t *const from = list->values.p_common;

	if (m == &models[UNIT] && m->rounds != 0)
		CHECK(!smlm_zephyr_speaker_quiet() && "memory read that is free");
	CHECK(from[m->next] == m->given[m->list][m->next] || m->rounds == 0);
	m->value = from[m->next++];
	m->repeats = list->repeats;
	if (m->next == list->length)
		end_list(m);
}

static void
start_list(model_t *m, uint32_t which)
{
	CHECK((m->waits[which] || m->rounds == 0) && "a list played that nobody gave");
	m->waits[which] = false;
	m->list = which;
	m->next = 0;
	load(m);
}

/* A period begins. */
static void
begin_period(model_t *m, uint64_t at)
{
	const int32_t asked = m->asked;

	m->began = at;
	m->asked = -1;
	if (asked >= 0) {
		m->rounds_left = rounds_most != 0 && rounds_most < m->rounds ? rounds_most :
		    m->rounds;
		start_list(m, (uint32_t)asked);
	} else if (m->repeats > 0) {
		m->repeats--;
	} else if (m->next < m->lists[m->list].length) {
		load(m);
	} else if (m->rounds_left > 0) {
		start_list(m, m->list ^ 1);
	}
}

void
nrf_pwm_task_trigger(NRF_PWM_Type *pwm, nrf_pwm_task_t task)
{
	model_t *const m = touch(pwm);

	CHECK(m->enabled);
	if (task == NRF_PWM_TASK_STOP) {
		if (m->runs)
			m->stops = true;
		else
			m->events[NRF_PWM_EVENT_STOPPED] = true;
		return;
	}
	CHECK(!m->stops && "a start of a unit that is about to stop");
	m->asked = task == NRF_PWM_TASK_SEQSTART0 ? 0 : 1;
	if (m->runs)
		return;
	CHECK(pins[m->pad] == LOW && "a pad that is no low output as it is taken");
	m->runs = true;
	begin_period(m, ticks);
}

/* The counts of the running period for which the pad is high. */
static uint32_t
high_of(const model_t *m)
{
	const uint32_t count = m->value & (HIGH_FIRST - 1u);
	const uint32_t first = count < m->top ? count : m->top;

	return ((m->value & HIGH_FIRST) != 0 ? first : m->top - first);
}

/*
 * The unit stops at the end of a period.  A list of which no more than the first values were
 * heard, since the stop came as it began, is not lost: it waits again.
 */
static void
end_period(model_t *m)
{
	if (m->pad == PAD) {
		CHECK(heard_count < HEARD_MOST && "a sound without an end");
		heard[heard_count].high = high_of(m);
		heard[heard_count++].at = m->began;
	}
	if (!m->stops) {
		begin_period(m, ticks);
		return;
	}
	m->runs = m->stops = false;
	m->asked = -1;
	m->waits[m->list] = m->waits[m->list] ||
	    (m->next <= again_most && m->lists[m->list].length == RUN);
	m->events[NRF_PWM_EVENT_STOPPED] = true;
}

static void
serve(uint32_t n)
{
	const model_t *const m = &models[n];
	const bool calls =
	    (m->events[NRF_PWM_EVENT_STOPPED] &&
	    (m->interrupts & NRF_PWM_INT_STOPPED_MASK) != 0) ||
	    (m->events[NRF_PWM_EVENT_SEQEND0] &&
	    (m->interrupts & NRF_PWM_INT_SEQEND0_MASK) != 0) ||
	    (m->events[NRF_PWM_EVENT_SEQEND1] &&
	    (m->interrupts & NRF_PWM_INT_SEQEND1_MASK) != 0);

	if (!calls)
		handlers[n].since = ticks;
	if (!calls || masked || in_a_handler || !handlers[n].enabled ||
	    ticks - handlers[n].since < late)
		return;
	in_a_handler = true;
	handlers[n].isr(handlers[n].which);
	in_a_handler = false;
}

static void
tick(void)
{
	ticks++;
	for (uint32_t n = 0; n < FAKE_UNITS; n++) {
		model_t *const m = &models[n];

		if (m->runs && (ticks - m->began) * STEPS_A_TICK ==
		    (uint64_t)m->top << m->divider)
			end_period(m);
		serve(n);
	}
}

static void
pass(uint64_t count)
{
	while (count-- > 0)
		tick();
}

/* ------------------------------------------------------- the pins and the kernel */

void
smlm_zephyr_pin_release(uint32_t pin)
{
	pins[pin] = FREE;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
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
	rings++;
}

const uint32_t smlm_zephyr_tick_hz = 16000000 / STEPS_A_TICK;

uint64_t
smlm_zephyr_now(void)
{
	return (ticks);
}

/* ------------------------------------------------------------------- the program */

static uint8_t sound[64 * BLOCK];

/* Every sample there is, in an order in which no run is like another. */
static void
make_noise(void)
{
	for (uint32_t i = 0; i < sizeof(sound); i++)
		sound[i] = (uint8_t)(i * 37 + i / 256);
}

static bool
send(smlm_samples_output_t *to, const uint8_t samples[], uint32_t count)
{
	const smlm_scope_t *const scope =
	    &smlm_samples_scopes[SMLM_KINDS_OPERATION_Samples_output_send];
	smlm_lent_t lent;

	if (scope->open(to, 0, 0, 0, &lent) != 0)
		return (false);
	memcpy(lent.room, samples, count);
	scope->close(to, count);
	return (true);
}

static void
fill(smlm_samples_output_t *to, const uint8_t samples[], uint32_t count, uint32_t *sent)
{
	while (*sent < count) {
		const uint32_t left = count - *sent, next = left < BLOCK ? left : BLOCK;

		if (!send(to, samples + *sent, next))
			return;
		*sent += next;
	}
}

static void
rest(void)
{
	for (uint32_t i = 0; !smlm_zephyr_speaker_quiet(); i++) {
		CHECK(i < 100 * RUN_TICKS && "a sound without an end");
		tick();
	}
	pass(2 * TICKS + late);
	CHECK(!models[UNIT].runs && !models[UNIT].enabled && pins[PAD] == LOW);
}

static void
play(const uint8_t samples[], uint32_t count)
{
	for (uint32_t sent = 0; sent < count; tick())
		fill(&place, samples, count, &sent);
	rest();
}

static const smlm_device_t *
entry(uint32_t kind, const char *name)
{
	const smlm_device_t *device = smlm_board.devices;

	while (device->kind != &smlm_kinds_table[kind] || strcmp(device->name, name) != 0)
		CHECK(++device < smlm_board.devices + smlm_board.device_count);
	return (device);
}

/* An engine's output at a board that stands still, with nothing heard. */
static void
renew(void)
{
	slow = late = rounds_most = held_access = 0;
	again_most = AT_ONCE;
	models[UNIT].waits[0] = models[UNIT].waits[1] = false;
	pass(4 * RUN_TICKS);
	memset(&place, 0, sizeof(place));
	heard_count = rings = 0;
	speaker = entry(SMLM_KINDS_KIND_Samples_output, "SPEAKER");
	speaker->configure(speaker->state, speaker->ready, &place, NULL, NULL, FINISH);
}

/* ------------- what the driver alone has to say: the same calls over a port that records */

static smlm_samples_output_t plain;
static int16_t levels[HEARD_MOST];
static uint32_t level_count, plain_runs;

static void	plain_none(smlm_samples_output_t *output)	{ (void)output; }
static bool	plain_stopped(smlm_samples_output_t *o)	{ (void)o; return (plain_runs == 0); }
static uint32_t	plain_lock(void)			{ return (0); }
static void	plain_unlock(uint32_t before)		{ (void)before; }

static void
plain_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	(void)output;
	memcpy(levels + level_count, run->levels, sizeof(run->levels));
	level_count += RUN;
	plain_runs++;
}

static const smlm_samples_port_t plain_port = { .rest = LOW_LEVEL, .silent_runs = 0,
	.open = plain_none, .stopped = plain_stopped, .start = plain_start, .stop = plain_none,
	.lock = plain_lock, .unlock = plain_unlock };

static void
make_plain(const uint8_t samples[], uint32_t count)
{
	static smlm_ready_t ready;
	uint32_t sent = 0;

	memset(&plain, 0, sizeof(plain));
	level_count = plain_runs = 0;
	smlm_samples_configure((void *)(uintptr_t)&plain_port, &ready, &plain, NULL, NULL,
	    FINISH);
	do {
		fill(&plain, samples, count, &sent);
		plain_runs--;
		smlm_samples_ended(&plain);
	} while (plain_runs > 0);
}

/* The counts of a period for which a level has the pad high. */
static uint32_t
counts_of(int32_t level)
{
	return ((uint32_t)((int64_t)(level - LOW_LEVEL) * COUNTS / 65536));
}

/*
 * From the period first on the driver's levels were heard, each for two periods, with
 * nothing between any two; the last one of all, which is rest, was cut by the stop.
 */
static void
check_heard(uint32_t first)
{
	CHECK(heard_count - first == level_count * PERIODS - 1);
	for (uint32_t i = first; i < heard_count; i++) {
		CHECK(heard[i].high == counts_of(levels[(i - first) / PERIODS]));
		CHECK(heard[i].at == heard[first].at + (uint64_t)(i - first) * TICKS);
	}
}

/* ------------------------------------------------------------------------ the cases */

/* A sound of any length, through the table: the pad is not driven before it, and low behind. */
static void
test_sound(void)
{
	static const uint32_t lengths[] = { 1, 2, 127, 128, 129, 512, 700, 4096, 20000 };

	make_noise();
	for (size_t i = 0; i < ARRAY_SIZE(lengths); i++) {
		renew();
		pass(RUN_TICKS);
		CHECK(pins[PAD] == FREE && heard_count == 0 && smlm_zephyr_speaker_quiet());
		play(sound, lengths[i]);
		make_plain(sound, lengths[i]);
		check_heard(0);
		CHECK(rings == level_count / RUN);
		pass(3 * RUN_TICKS);
		CHECK(heard_count == level_count * PERIODS - 1);
	}
}

/* The greatest level, the least and silence, each as the share of a period that it is. */
static void
test_levels(void)
{
	static const struct {
		uint8_t		sample;
		uint32_t	high;
	} shares[] = { { 0x80, 495 }, { 0xff, 250 }, { 0x7f, 250 }, { 0x00, 4 } };

	for (size_t i = 0; i < ARRAY_SIZE(shares); i++) {
		uint32_t count = 0;

		renew();
		memset(sound, shares[i].sample, BLOCK);
		play(sound, BLOCK);
		for (uint32_t k = 0; k < heard_count; k++)
			count += heard[k].high == shares[i].high;
		CHECK(count >= BLOCK * PERIODS && count <= (BLOCK + 2) * PERIODS);
		CHECK(heard[0].high <= 4 && heard[heard_count - 1].high == 0);
	}
}

/*
 * A sound that tells its place: each sample is one of two levels that no way from rest or
 * to it has, and the lengths of the stretches count up.
 */
enum { STRETCHES = 60, TOLD = STRETCHES * (STRETCHES + 1) / 2 };

static void
make_told(void)
{
	uint32_t at = 0;

	for (uint32_t i = 1; i <= STRETCHES; i++)
		for (uint32_t k = 0; k < i; k++)
			sound[at++] = i % 2 != 0 ? 0xe0 : 0xd7;
}

/*
 * The stretches come in their order, each with two periods of every sample, where silence
 * may stand between any two samples.  A stretch may have as many periods more or less as
 * slips says: a stop cuts one from the sample before it, and a run that began in the moment
 * of a stop is heard with its first period twice.
 */
static void
check_told(uint32_t slips)
{
	const uint32_t high[2] = { 252, 254 };
	uint32_t stretch = 1, periods = 0;

	for (uint32_t i = 0; i < heard_count; i++) {
		if (heard[i].high != high[0] && heard[i].high != high[1])
			continue;
		if (heard[i].high != high[stretch % 2 == 0]) {
			CHECK(periods + slips >= stretch * PERIODS &&
			    periods <= stretch * PERIODS + slips);
			stretch++;
			periods = 0;
		}
		CHECK(heard[i].high == high[stretch % 2 == 0]);
		periods++;
	}
	CHECK(stretch == STRETCHES && periods + slips >= stretch * PERIODS);
}

/*
 * A handler that is late by any time up to three runs, once: a gap of silence and then
 * the sound from where it was, with no run twice and none lost.  (test_held_up has the one
 * way to hear a run twice.)
 */
static void
test_late(void)
{
	make_told();
	for (uint32_t at = 0; at < 2 * RUN_TICKS; at += RUN_TICKS / 9)
		for (uint32_t by = 1; by < 3 * RUN_TICKS; by += RUN_TICKS / 7) {
			uint32_t sent = 0;

			renew();
			fill(&place, sound, TOLD, &sent);
			CHECK(sent == TOLD);
			pass(at);
			late = by;
			pass(by + 2);
			late = 0;
			rest();
			check_told(1);
		}
}

/*
 * A sound that comes at every tick around the end of the one before, while time goes on
 * between any two accesses to the unit: the handler, a stop and a beginning in every order.
 */
static void
test_around_a_stop(void)
{
	make_told();
	for (uint32_t pace = 0; pace <= 2; pace++)
		for (uint32_t comes = 0; comes <= 3 * TICKS; comes += 7)
			for (uint32_t at = 0; at < 6 * TICKS; at++) {
				const uint8_t first = 0xff;
				uint32_t sent = 0;

				renew();
				CHECK(send(&place, &first, 1));
				/* To the last run's last three values. */
				while (place.playing > 1 || models[UNIT].next < RUN - 3)
					tick();
				pass(at);
				slow = pace;
				late = comes;
				fill(&place, sound, TOLD, &sent);
				while (sent < TOLD) {
					tick();
					fill(&place, sound, TOLD, &sent);
				}
				rest();
				check_told(1);
			}
}

/*
 * The same with runs that are given while the newest one ends, in the middle of a sound:
 * the handler comes as late as leaves the moment.  The slowest pace is that of a handler
 * which another one holds up for longer than a period at each of its looks.
 */
static void
test_around_an_end(void)
{
	static const uint32_t paces[] = { 0, 1, 2, TICKS + 2 };

	make_told();
	for (size_t i = 0; i < ARRAY_SIZE(paces); i++)
		for (uint32_t comes = RUN_TICKS - 8 * TICKS; comes < RUN_TICKS + 2 * TICKS;
		    comes++) {
			renew();
			slow = paces[i];
			late = comes;
			play(sound, TOLD);
			/* Each run may slip, and two of them in one stretch. */
			check_told(2 * (1 + paces[i] / TICKS * AT_ONCE));
		}
}

/*
 * Runs that are given while the newest one ends, where one access, each in turn, is held up
 * for longer than a run.  A run may be heard again from its beginning then, and none is told
 * of or written while the unit reads it.
 */
static void
test_held_up(void)
{
	make_told();
	for (uint32_t comes = RUN_TICKS - 90; comes <= RUN_TICKS - 70; comes++)
		for (uint32_t access = 1; access <= 170; access++) {
			renew();
			again_most = RUN;
			slow = 2;
			late = comes;
			held_access = access;
			held_ticks = RUN_TICKS + 6 * TICKS;
			play(sound, 2 * BLOCK);
		}
}

/*
 * The last two runs of a sound end before the handler comes for the first of them, or as it
 * looks, held up at each look by another: both are told of, and the unit is off.
 */
static void
test_last_two(void)
{
	const uint8_t one = 0xff;

	for (uint32_t comes = RUN_TICKS - 8 * TICKS; comes < RUN_TICKS + 2 * TICKS; comes++) {
		renew();
		CHECK(send(&place, &one, 1));
		while (place.accepted > 0 || place.owes_rest || place.playing < 2)
			tick();
		slow = TICKS + 2;
		late = comes;
		rest();
	}
}

/* The unit's count of its rounds ends in a sound: that goes on, one period shorter there. */
static void
test_rounds(void)
{
	const uint32_t length = 12 * BLOCK;
	uint32_t at = 0;

	make_noise();
	renew();
	CHECK(speaker != NULL);
	rounds_most = 3;
	play(sound, length);
	CHECK(models[UNIT].rounds == 65535);
	make_plain(sound, length);
	for (uint32_t i = 0; i < level_count; i++) {
		/* The last value of each third run at the second place. */
		const bool cut = (i + 1) % (2 * 3 * RUN) == 0 || i + 1 == level_count;

		for (uint32_t k = 0; k < (cut ? 1 : PERIODS); k++, at++) {
			CHECK(at < heard_count && heard[at].high == counts_of(levels[i]));
			CHECK(heard[at].at == heard[0].at + (uint64_t)at * TICKS);
		}
	}
	CHECK(at == heard_count);
}

/* Each end in the middle of a sound, behind which nothing reads the place. */
static void
test_ends(void)
{
	static const uint32_t ends[] = { FINISH, CUT };

	make_noise();
	for (size_t i = 0; i < ARRAY_SIZE(ends); i++) {
		uint32_t sent = 0;

		renew();
		fill(&place, sound, 8 * BLOCK, &sent);
		pass(5 * RUN_TICKS / 2);
		speaker->reset(&place, ends[i]);
		rest();
		memset(&place, 0xa5, sizeof(place));
		pass(3 * RUN_TICKS);
		CHECK(heard[heard_count - 1].high == 0);
		if (ends[i] == FINISH) {
			make_plain(sound, 8 * BLOCK);
			check_heard(0);
		} else {
			CHECK(heard_count < 7 * RUN * PERIODS);
		}
	}
}

/*
 * A firmware that has failed, whose handler comes no more: silence in two runs by itself,
 * and at once where it is stopped.  Nothing plays behind that, so this case is the last.
 */
static void
test_failure(void)
{
	for (uint32_t stops = 0; stops < 2; stops++) {
		uint32_t sent = 0;

		make_noise();
		renew();
		fill(&place, sound, 8 * BLOCK, &sent);
		pass(RUN_TICKS / 2);
		masked = true;
		if (stops != 0)
			smlm_zephyr_player_stop();
		pass(stops != 0 ? TICKS : 2 * RUN_TICKS);
		CHECK(!models[UNIT].runs && pins[PAD] == LOW);
		if (stops == 0) {
			masked = false;
			rest();
		}
	}
}

/* A note and a sound in turn, as no program has them, by one interrupt. */
static void
test_wave_beside(void)
{
	const smlm_device_t *const wave = entry(SMLM_KINDS_KIND_Pwm_output, "SPEAKER");

	make_noise();
	renew();
	play(sound, 1000);
	wave->configure(wave->state, NULL, NULL, NULL, NULL,
	    SMLM_KINDS_END_Pwm_output_release);
	heard_count = 0;
	CHECK(wave->calls[SMLM_KINDS_OPERATION_Pwm_output_set](wave->state, 1000000, 500000,
	    0) == 0);
	pass(5 * 320 + 2);
	CHECK(heard_count == 5 && heard[4].high * 2 == models[UNIT].top);
	wave->reset(wave->state, SMLM_KINDS_END_Pwm_output_release);
	pass(2 * 320);
	CHECK(!models[UNIT].runs && !models[UNIT].enabled);
}

/* One of SPEAKER's two entries, and no wave on P2 beside either; the other waves go on. */
static void
test_table(void)
{
	const uint32_t pwm = SMLM_KINDS_KIND_Pwm_output;
	const uint32_t samples = SMLM_KINDS_KIND_Samples_output;
	const uint32_t pin = SMLM_KINDS_KIND_Pin_output;
	uint32_t count = 0;
	char line[256];
	smlm_unit_t unit = { 0 };

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		count += smlm_board.devices[i].kind == &smlm_kinds_table[samples];
	CHECK(count == 1);
	CHECK(smlm_load_two(&unit, pwm, "P2", samples, "SPEAKER", line, sizeof(line)) ==
	    SMLM_ERR_CATALOG);
	CHECK(strcmp(line, "lamp: blue = \"SPEAKER\": SPEAKER shares a part of the chip "
	    "with P2, which this app itself uses (red)") == 0);
	CHECK(smlm_load_two(&unit, pwm, "SPEAKER", samples, "SPEAKER", line, sizeof(line)) ==
	    SMLM_ERR_CATALOG);
	CHECK(strstr(line, "red") != NULL && strstr(line, "blue = \"SPEAKER\"") != NULL);
	CHECK(smlm_load_two(&unit, samples, "SPEAKER", samples, "SPEAKER", line,
	    sizeof(line)) == SMLM_ERR_CATALOG);
	CHECK(smlm_load_two(&unit, pwm, "P0", samples, "SPEAKER", line, sizeof(line)) ==
	    SMLM_OK);
	CHECK(smlm_load_two(&unit, pin, "P2", samples, "SPEAKER", line, sizeof(line)) ==
	    SMLM_OK);
}

/* All the cases, or the one that the line names. */
int
main(int argc, char *argv[])
{
	static const struct {
		const char	*name;
		void		(*run)(void);
	} cases[] = { { "test_sound", test_sound }, { "test_levels", test_levels },
	    { "test_late", test_late }, { "test_around_a_stop", test_around_a_stop },
	    { "test_around_an_end", test_around_an_end }, { "test_held_up", test_held_up },
	    { "test_last_two", test_last_two },
	    { "test_rounds", test_rounds },
	    { "test_ends", test_ends }, { "test_wave_beside", test_wave_beside },
	    { "test_table", test_table }, { "test_failure", test_failure } };

	for (uint32_t n = 0; n < FAKE_UNITS; n++)
		models[n].asked = -1;
	running = "main";
	CHECK(fake_waves_init() == 0);
	for (size_t i = 0; i < ARRAY_SIZE(cases); i++)
		if (argc < 2 || strcmp(argv[1], cases[i].name) == 0) {
			running = cases[i].name;
			cases[i].run();
		}
	return (0);
}
