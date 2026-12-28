/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Timed pulses on a board, asked for as a program's are, through the entry of the board's
 * table, with nothing wired.  The chip itself plays what a part would answer: a second PWM
 * unit has the line, from the rise of the trigger on, and one timer takes the time of
 * every change of a pad.  What the recorder tells is held to these.
 *
 * It needs nobody: it says what it finds as lines of text on the board's console, a run
 * behind another, and each run ends with a line that says whether it passed.  Where the
 * firmware has a radio, what this sends beside the turns is said and fails nothing.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "pins.h"
#include "recorder.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "test_pulse_pad.h"
#include "test_says.h"

enum {
	EXCHANGE = SMLM_KINDS_OPERATION_Pulse_line_exchange,
	ANSWER = SMLM_KINDS_OPERATION_Pulse_line_answer,
	STEPS = SMLM_TEST_STEPS,
	SLACK = SMLM_PULSE_SLACK * STEPS,
	LINES = 2,
	LEFT = 0xa5,
	GUARD = 16,
	TURNS = 50,			/* of one wave */
	BITS = 40,			/* of a DHT22's answer */
	STEADY = 41,			/* pairs of the wave of short stretches */
	SHORTEST = 10,
	BESIDE_US = 1000,		/* that a turn may take beside its own time */
	BOUND_US = 200000,		/* behind which a turn is given up */
	WINDOW_US = 10000000,		/* of the radio */
};

/* The pads by their entries: a line, a trigger, and each the other's. */
enum { LINE, TRIGGER };
static const uint32_t pads[] = { SMLM_ZEPHYR_PULSE_LINE, SMLM_ZEPHYR_PULSE_TRIGGER };
static const smlm_device_t entries[] = {
	{ .state = SMLM_NUMBER_STATE(SMLM_ZEPHYR_PULSE_LINE) },
	{ .state = SMLM_NUMBER_STATE(SMLM_ZEPHYR_PULSE_TRIGGER) },
};
const smlm_board_t smlm_board = { .devices = entries,
    .device_count = sizeof(entries) / sizeof(entries[0]) };

static const smlm_device_t recorder[] = { SMLM_ZEPHYR_RECORDER_ENTRY(0) };

/* The lines' places as an arena has them, and behind each what the recorder leaves. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t bytes[sizeof(smlm_zephyr_timed_line_t) + GUARD];
} places[LINES];

static smlm_test_pair_t wave[SMLM_TEST_MOST_PAIRS];

/* Half of the turns are waited for asleep, as an engine with nothing to do waits. */
static bool asleep;

static uint32_t longest;	/* microseconds that a turn took, from exchange to report */
static int32_t earliest, latest;	/* the first times of a wave, in steps */

/*
 * Turns in which the timer's handler came too late for a change, which is the test's own
 * loss and none of the recorder's.
 */
static uint32_t missed;
enum { MOST_MISSED = 20 };	/* of the pulses' turns, each of which is made again */

static uint32_t
us_since(uint64_t tick)
{
	return ((uint32_t)((smlm_zephyr_now() - tick) * 1000000 / smlm_zephyr_tick_hz));
}

static void
wait_us(uint32_t us)
{
	const uint64_t began = smlm_zephyr_now();

	while (us_since(began) < us)
		;
}

static void
say_steps(const char *name, int32_t steps)
{
	smlm_test_say(name);
	smlm_test_say(steps < 0 ? ": -" : ": ");
	smlm_test_say_number((uint32_t)(steps < 0 ? -steps : steps) * 1000 / STEPS);
	smlm_test_say("\r\n");
}

/* ------------------------------------------------------------------- lines and turns */

static void
configure(uint32_t which, uint32_t line, uint32_t trigger)
{
	const int64_t values[SMLM_KINDS_PARAMETERS_Pulse_line] = {
		[SMLM_KINDS_PARAMETER_Pulse_line_line] = line,
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = trigger,
	};

	__builtin_memset(&places[which], 0, sizeof(places[which]));
	__builtin_memset(places[which].bytes + recorder->storage.fixed, LEFT, GUARD);
	smlm_zephyr_recorder_ready[which].signaled = 0;
	recorder->configure(recorder->state, &smlm_zephyr_recorder_ready[which],
	    &places[which], values, NULL, SMLM_KINDS_END_Pulse_line_finish);
	wait_us(100);
}

static bool
falls_quiet(void)
{
	const uint64_t began = smlm_zephyr_now();

	while (!smlm_zephyr_recorder_quiet()) {
		if (us_since(began) > LINES * BOUND_US)
			return (smlm_test_fail("not quiet, a turn that never ended", 0));
		if (asleep)
			smlm_zephyr_idle_until(began +
			    BOUND_US * (uint64_t)smlm_zephyr_tick_hz / 1000000);
	}
	return (true);
}

static bool
ask(uint32_t which, uint32_t pulse, uint32_t count)
{
	return (recorder->calls[EXCHANGE](&places[which], pulse, count, 0) == 0 ||
	    smlm_test_fail("an exchange is refused, of the pulse", pulse));
}

static bool
turn(uint32_t which, uint32_t pulse, uint32_t count)
{
	const uint64_t began = smlm_zephyr_now();
	uint32_t took;

	if (!ask(which, pulse, count) || !falls_quiet())
		return (false);
	took = us_since(began);
	if (took > longest)
		longest = took;
	return (took <= SMLM_PULSE_TURN + BESIDE_US ||
	    smlm_test_fail("a turn takes microseconds", took));
}

/* What the last turn told: how many times, which stand until the line's next turn. */
static uint32_t
times_told(uint32_t which, smlm_lent_t *lent)
{
	*lent = (smlm_lent_t){ 0 };
	if (recorder->scopes[ANSWER].open(&places[which], 0, 0, 0, lent) != 0)
		return (UINT32_MAX);
	recorder->scopes[ANSWER].close(&places[which], 0);
	return ((uint32_t)lent->length / 2);
}

static uint32_t
time_told(const smlm_lent_t *lent, uint32_t which)
{
	return (lent->bytes[2 * which] | (uint32_t)lent->bytes[2 * which + 1] << 8);
}

static bool
near(int32_t error)
{
	return (error <= SLACK && error >= -SLACK);
}

static bool
guards_stand(uint32_t lines)
{
	for (uint32_t which = 0; which < lines; which++)
		for (uint32_t i = 0; i < GUARD; i++)
			if (places[which].bytes[recorder->storage.fixed + i] != LEFT)
				return (smlm_test_fail("written behind the place", which));
	return (true);
}

/* --------------------------------------------------------------------- the pulse */

/* A pulse of the length that is asked for, and no shorter, on the pad that it is for. */
static bool
pulse_is_right(uint32_t pulse, const uint32_t *at, uint32_t changes)
{
	const uint32_t length = at[1] - at[0];

	if (changes != 2)
		return (smlm_test_fail("changes of the pulse's pad", changes));
	return ((length + STEPS / 2 >= pulse * STEPS && length <= pulse * STEPS + SLACK) ||
	    smlm_test_fail("a pulse out of the kind's figures", length / STEPS));
}

static const uint32_t pulses[] = { 10, 11, 15, 1000, 2000, 20000, SMLM_PULSE_LONGEST };

/* The pulse on the line's own pad, of which the reply tells. */
static void
test_own_pad(void)
{
	configure(0, LINE, LINE);
	for (uint32_t i = 0; i < 2 * sizeof(pulses) / sizeof(pulses[0]); i++) {
		const uint32_t pulse = pulses[i / 2];
		const uint32_t *at;
		uint32_t changes;
		smlm_lent_t lent;

		asleep = i % 2 != 0;
		smlm_test_watch_begin(pads[LINE]);
		if (!turn(0, pulse, 2))
			return;
		changes = smlm_test_watch_end(&at);
		if (changes < 2 && missed < MOST_MISSED) {
			missed++;
			i--;
			(void)times_told(0, &lent);
			continue;
		}
		if (!pulse_is_right(pulse, at, changes))
			return;
		if (times_told(0, &lent) != 1) {
			(void)smlm_test_fail("times told of its own pulse", pulse);
			return;
		}
		if (!near((int32_t)(time_told(&lent, 0) * STEPS) -
		    (int32_t)(at[1] - at[0]))) {
			(void)smlm_test_fail("its own pulse told as", time_told(&lent, 0));
			return;
		}
	}
	smlm_test_say("a pulse on the line's own pad, and what is told of it\r\n");
}

/* A line that nothing pulls low is told as one low time of 0. */
static bool
told_at_rest(uint32_t which)
{
	smlm_lent_t lent;
	const uint32_t told = times_told(which, &lent);

	return ((told == 1 && time_told(&lent, 0) == 0) ||
	    smlm_test_fail("times of a line at rest", told));
}

static void
test_trigger(void)
{
	configure(0, LINE, TRIGGER);
	smlm_test_rest_low(pads[TRIGGER]);
	for (uint32_t i = 0; i < 2 * sizeof(pulses) / sizeof(pulses[0]); i++) {
		const uint32_t pulse = pulses[i / 2];
		const uint32_t *at;
		uint32_t changes;
		smlm_lent_t lent;

		asleep = i % 2 != 0;
		smlm_test_watch_begin(pads[TRIGGER]);
		if (!turn(0, pulse, 2))
			return;
		changes = smlm_test_watch_end(&at);
		if (changes < 2 && missed < MOST_MISSED) {
			missed++;
			i--;
			(void)times_told(0, &lent);
			continue;
		}
		if (!pulse_is_right(pulse, at, changes))
			return;
		if (!told_at_rest(0))
			return;
	}
	smlm_test_say("a pulse on the trigger, and a line at rest\r\n");
}

/*
 * Nothing listens to a trigger but its part, as in a program's use: behind its pulse it is
 * low for as long as the unit that played it is on, and after.
 */
static void
test_trigger_rests(void)
{
	enum { BEHIND_US = 100 };
	const uint64_t began = smlm_zephyr_now();
	smlm_lent_t lent;
	uint32_t high = 0;

	configure(0, LINE, TRIGGER);
	if (!ask(0, SHORTEST, 2))
		return;
	wait_us(BEHIND_US);
	while (!smlm_zephyr_recorder_quiet() && us_since(began) < BOUND_US)
		high += smlm_test_pad_high(pads[TRIGGER]) ? 1 : 0;
	high += smlm_test_pad_high(pads[TRIGGER]) ? 1 : 0;
	(void)times_told(0, &lent);
	if (high > 0)
		(void)smlm_test_fail("a trigger that is high at rest", high);
	else
		smlm_test_say("a trigger that nothing listens to rests low\r\n");
}

/* ----------------------------------------------------------------------- a part */

/*
 * One turn of a line whose part plays the wave, every time of it held to the timer's, or
 * where the timer has not all of them to the wave's own lengths, which the same crystal
 * makes.
 */
static bool
wave_told(uint32_t which, uint32_t trigger, uint32_t pulse, uint32_t pairs)
{
	const uint32_t *at;
	uint32_t before, changes, told;
	bool timed;
	smlm_lent_t lent;

	smlm_test_wave_on(pads[1 - trigger], pads[trigger], wave, pairs);
	smlm_test_watch_begin(pads[1 - trigger]);
	if (!turn(which, pulse, SMLM_PULSE_TIMES))
		return (false);
	changes = smlm_test_watch_end(&at);
	before = smlm_test_wave_began();
	smlm_test_wave_off();
	if (changes > 2 * pairs)
		return (smlm_test_fail("changes of a wave that the timer has", changes));
	timed = changes == 2 * pairs;
	missed += timed ? 0 : 1;
	told = times_told(which, &lent);
	if (told != 2 * pairs)
		return (smlm_test_fail("changes of a wave that are told", told));
	for (uint32_t i = 0; i < told; i++) {
		const uint32_t played = i % 2 == 0 ? wave[i / 2].low : wave[i / 2].high;
		const int32_t error = (int32_t)(time_told(&lent, i) * STEPS) -
		    (int32_t)(timed ? at[i] - before : played * STEPS);

		if (i == 0 && timed && error < earliest)
			earliest = error;
		if (i == 0 && timed && error > latest)
			latest = error;
		if (!near(error)) {
			say_steps("a time is wrong by nanoseconds", error);
			return (smlm_test_fail("a time told wrong, by its place", i));
		}
		before = at[i];
	}
	/*
	 * A pulse that begins at the known sample or behind it is told a sample early at
	 * the most: the next eighth of a microsecond says that the known one is too late.
	 */
	return (earliest >= -SMLM_ZEPHYR_SAMPLE_US * STEPS - STEPS / 8 ||
	    smlm_test_fail("the known sample is too late, by a first time that is early",
	    (uint32_t)-earliest * 1000 / STEPS));
}

static bool
turns_of(uint32_t pairs, const char *what)
{
	earliest = INT32_MAX;
	latest = INT32_MIN;
	for (uint32_t i = 0; i < TURNS; i++) {
		asleep = i % 2 != 0;
		wait_us(100 + i * 7);
		/* The first change is at an odd microsecond in one turn of two. */
		wave[0].low ^= 1;
		if (!wave_told(0, TRIGGER, SHORTEST, pairs))
			return (false);
	}
	smlm_test_say(what);
	smlm_test_say("\r\n");
	if (earliest <= latest) {
		say_steps("  first time, nanoseconds late at the least", earliest);
		say_steps("  first time, nanoseconds late at the most", latest);
	}
	return (true);
}

/* A distance sensor's echo, a DHT22's answer, and the shortest stretches there are. */
static void
play_waves(void)
{
	wave[0] = (smlm_test_pair_t){ .low = 450, .high = 5831 };
	if (!turns_of(1, "an echo"))
		return;
	wave[0] = (smlm_test_pair_t){ .low = 30, .high = 80 };
	wave[1] = (smlm_test_pair_t){ .low = 80, .high = 80 };
	for (uint32_t i = 0; i < BITS; i++)
		wave[2 + i] = (smlm_test_pair_t){ .low = 50,
		    .high = i % 3 == 0 ? 70 : 27 };
	if (!turns_of(2 + BITS, "the answer of a DHT22"))
		return;
	for (uint32_t i = 0; i < STEADY; i++)
		wave[i] = (smlm_test_pair_t){ .low = SHORTEST, .high = SHORTEST };
	if (turns_of(STEADY, "stretches of 10 microseconds"))
		(void)guards_stand(1);
}

static void
test_waves(void)
{
	configure(0, LINE, TRIGGER);
	smlm_test_rest_low(pads[LINE]);
	smlm_test_rest_low(pads[TRIGGER]);
	play_waves();
}

/* Two lines that ask at once have their turns one behind the other, each its own part's. */
static void
test_two_lines(void)
{
	smlm_lent_t lent;

	asleep = true;
	configure(0, LINE, TRIGGER);
	configure(1, LINE, LINE);
	if (!ask(0, SHORTEST, 2) || !ask(1, 1000, 2) || !falls_quiet())
		return;
	if (!told_at_rest(0) || times_told(1, &lent) != 1 ||
	    smlm_zephyr_recorder_ready[0].signaled != 1 ||
	    smlm_zephyr_recorder_ready[1].signaled != 1) {
		(void)smlm_test_fail("two lines that share the recorder", 0);
		return;
	}
	if (guards_stand(LINES))
		smlm_test_say("two lines in turn\r\n");
}

/* A turn goes on behind its engine's end, and then nothing writes its place. */
static void
test_given_up(void)
{
	const uint8_t *const place = (const uint8_t *)places;

	asleep = false;
	configure(0, LINE, TRIGGER);
	if (!ask(0, SHORTEST, 2))
		return;
	wait_us(2000);
	recorder->reset(&places[0], SMLM_KINDS_END_Pulse_line_finish);
	if (smlm_zephyr_recorder_quiet())
		(void)smlm_test_fail("quiet with a turn", 0);
	if (!falls_quiet())
		return;
	__builtin_memset(places, LEFT, sizeof(places));
	wait_us(100000);
	for (uint32_t i = 0; i < sizeof(places); i++)
		if (place[i] != LEFT) {
			(void)smlm_test_fail("a place written at", i);
			return;
		}
	smlm_test_say("a turn that outlasts its engine\r\n");
}

/* ---------------------------------------------------------------------- the radio */

/* How often the radio goes to send with the recorder at rest, and with it at work. */
static void
say_radio(void)
{
	uint32_t before = smlm_test_radio_sent();
	uint64_t began = smlm_zephyr_now();

	smlm_test_say_value("microseconds between two events of a connection",
	    smlm_test_radio_now().interval);
	wait_us(WINDOW_US);
	smlm_test_say_value("sent beside no turn", smlm_test_radio_sent() - before);
	configure(0, LINE, TRIGGER);
	asleep = true;
	before = smlm_test_radio_sent();
	began = smlm_zephyr_now();
	while (us_since(began) < WINDOW_US)
		if (!turn(0, SHORTEST, 2) || !told_at_rest(0))
			return;
	smlm_test_say_value("sent beside turns without a pause",
	    smlm_test_radio_sent() - before);
	smlm_test_say_value("connections that have ended", smlm_test_radio_now().ends);
}

/* No pad of the test's is asked to tell of its changes. */
void
smlm_zephyr_pin_changed(uint32_t pin)
{
	(void)pin;
}

/* The firmware ends here and the chip halts, so nothing is said behind this line. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)smlm_test_fail("a fatal error, by Zephyr's number", fault->reason);
}

void
smlm_zephyr_main(void)
{
	bool radio;

	smlm_test_pulse_ready();
	radio = smlm_test_radio_on();
	for (uint32_t run = 1;; run++) {
		wait_us(3000000);
		smlm_test_say("\r\npulses, " SMLM_ZEPHYR_PULSE_SAYS ", run ");
		smlm_test_say_number(run);
		smlm_test_say(radio ? ", beside the radio\r\n" : "\r\n");
		smlm_test_failures = 0;
		longest = missed = 0;
		test_own_pad();
		test_trigger();
		test_trigger_rests();
		test_waves();
		test_two_lines();
		test_given_up();
		if (radio)
			say_radio();
		smlm_test_say_value("microseconds from an exchange to its report", longest);
		smlm_test_say_value("turns that the test's own timer lost a change of",
		    missed);
		smlm_test_say(smlm_test_failures > 0 ? "pulses: FAILED\r\n" :
		    "pulses: PASSED\r\n");
	}
}
