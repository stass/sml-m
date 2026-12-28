/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a chip of Nordic's can keep of a timed pulse, on a board with nothing wired: one
 * pad that is pulled low and watched at once, a wave that the chip plays on that pad
 * itself, and two recorders of it, beside the radio where the firmware has one.  The
 * first recorder is an SPI controller whose data in samples the pad, while a PWM unit
 * plays the pulse, with no interrupt before the end.  The second takes an interrupt for
 * each change.
 *
 * It needs nobody: it says what it finds as lines of text on the board's console, a run
 * behind another, and each run ends with a line that says whether the first recorder
 * kept the figures of the kind.  What the second loses, and what the radio does, is said
 * and fails nothing.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pulse.h"
#include "pulse_samples.h"
#include "smlm_zephyr.h"
#include "test_pulse_pad.h"
#include "test_says.h"

enum {
	LINE = SMLM_ZEPHYR_PULSE_LINE,
	TRIGGER = SMLM_ZEPHYR_PULSE_TRIGGER,
	CLOCK = SMLM_ZEPHYR_PULSE_CLOCK,
	CORE_MHZ = 16,
	SLACK = SMLM_PULSE_SLACK,
	TURN = SMLM_PULSE_TURN,
	LONGEST = SMLM_PULSE_LONGEST,
	TIMES = SMLM_PULSE_TIMES,
	WATCH_STEPS = 8,		/* the most that the watch itself is wrong */
	LEAD_US = 64,			/* more than the samples before a pulse take */
	SAMPLES = 8192 + 8,		/* bytes: both, at a microsecond a sample */
	STARTS = 50,			/* pulses by which the lead is found */
	ROOM = 96,			/* times: a reply's and the wave's first */
	TURNS = 50,			/* of one wave */
	BITS = 40,			/* of a DHT's answer */
	STEADY = 41,			/* pairs of the wave of short stretches */
	SHORTEST = 10,
	WINDOW_US = 10000000,		/* of the radio */
	BOUND_US = 200000,		/* behind which a turn is given up */
};

static uint32_t samples[SAMPLES / sizeof(uint32_t)];
static uint16_t times[ROOM];
static uint32_t captured[ROOM];
static bool captured_high;	/* the pad's level when the taking began */
static bool radio;

/* A wave: a first pair, which says where it begins, its own, and one that ends it. */
static struct {
	smlm_test_pair_t	pairs[SMLM_TEST_MOST_PAIRS];
	uint32_t		count;
	uint32_t		length;		/* microseconds */
} wave;
static const smlm_test_pair_t lead = { .low = 100, .high = 200 };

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

/* A time of the chip's timer, in microseconds and tenths. */
static void
say_steps(uint32_t steps)
{
	const uint32_t tenths = (steps * 10 + SMLM_TEST_STEPS / 2) / SMLM_TEST_STEPS;

	smlm_test_say_number(tenths / 10);
	smlm_test_say(".");
	smlm_test_say_number(tenths % 10);
}

static uint32_t
apart(uint32_t one, uint32_t other)
{
	return (one > other ? one - other : other - one);
}

/* ------------------------------------------------------------- the sampler's turns */

static bool
wait_for_end(void)
{
	const uint64_t began = smlm_zephyr_now();

	while (!smlm_test_sampler_done())
		if (us_since(began) > BOUND_US)
			return (smlm_test_fail("a turn that does not end", 0));
	return (true);
}

/* A turn's time in whole words of samples, no more than the longest turn. */
static uint32_t
bits_of(uint32_t us, uint32_t period)
{
	const uint32_t bits = (us + period - 1) / period;
	const uint32_t whole = (bits + 31) / 32 * 32;

	return (whole > SAMPLES * 8 ? SAMPLES * 8 : whole);
}

static uint32_t
bits_in_turn(uint32_t period)
{
	return ((TURN + period - 1) / period);
}

static smlm_test_sampler_t
sampler_of(uint32_t period, uint32_t bits, uint32_t out)
{
	return ((smlm_test_sampler_t){ .samples = samples, .bytes = bits / 8,
	    .divisor = CORE_MHZ * period, .out = out, .in = LINE, .clock = CLOCK });
}

/*
 * A turn of the sampler and the wave that is on.  From its start to its first sample the
 * sampler takes some microseconds, more than a time may be wrong, so it starts first.
 * Nobody comes between the two, so the wave begins at the same sample in every turn, or at
 * the next where it falls between them.
 */
static bool
listen(const smlm_test_sampler_t *sampler, bool (*wait)(void))
{
	const uint32_t before = smlm_test_mask();
	bool ended;

	smlm_test_sampler_on(sampler);
	smlm_test_sampler_lead();
	smlm_test_wave_start();
	smlm_test_unmask(before);
	ended = wait();
	smlm_test_sampler_off();
	smlm_test_wave_off();
	return (ended);
}

/* A wait in which the processor reads and writes RAM as fast as it can. */
static bool
wait_at_work(void)
{
	static volatile uint32_t words[64];
	const uint64_t began = smlm_zephyr_now();

	while (!smlm_test_sampler_done()) {
		for (uint32_t i = 0; i < 64; i++)
			words[i] = words[63 - i] + 1;
		if (us_since(began) > BOUND_US)
			return (smlm_test_fail("a turn that does not end", 0));
	}
	return (true);
}

static void
say_clock(uint32_t period)
{
	smlm_test_say("a sample each ");
	smlm_test_say_number(period);
	smlm_test_say(" us");
}

/* ------------------------------------------------------------------ one pad's facts */

/*
 * A controller's data out and its data in on the one pad: the level before its first bit,
 * and what it hears of a pulse of 96 samples that its data out plays.  A controller
 * without a pad for its clock may do nothing, which is said and fails nothing.
 */
static void
test_data_out(uint32_t clock)
{
	enum { PLAYED = 96 };
	smlm_test_sampler_t sampler = sampler_of(1, 256, LINE);
	const uint64_t began = smlm_zephyr_now();
	uint32_t found;

	sampler.clock = clock;
	smlm_test_say(clock == SMLM_TEST_NO_PAD ?
	    "data out and data in on one pad, no pad for the clock: " :
	    "data out and data in on one pad: ");
	for (uint32_t i = 0; i < 256 / 32; i++)
		samples[i] = i < PLAYED / 32 ? 0 : UINT32_MAX;
	smlm_test_captures_begin(LINE, captured, ROOM, true);
	smlm_test_sampler_on(&sampler);
	wait_us(100);
	smlm_test_say(smlm_test_pad_high(LINE) ? "high before its turn, " :
	    "low before its turn, ");
	smlm_test_sampler_start();
	while (!smlm_test_sampler_done() && us_since(began) < BOUND_US)
		;
	wait_us(100);
	smlm_test_say(smlm_test_pad_high(LINE) ? "high behind it, " : "low behind it, ");
	if (!smlm_test_sampler_done()) {
		smlm_test_say("which did not end\r\n");
		smlm_test_sampler_off();
		(void)smlm_test_captures_end();
		return;
	}
	smlm_test_sampler_off();
	found = smlm_pulse_samples_times(samples, 0, 256, 1, times, ROOM);
	smlm_test_say("changes ");
	smlm_test_say_number(smlm_test_captures_end().interrupts);
	smlm_test_say(", times ");
	smlm_test_say_number(found);
	smlm_test_say(", the first ");
	smlm_test_say_number(found > 0 ? times[0] : 0);
	smlm_test_say(" of 96\r\n");
}

static void
test_one_pad(void)
{
	const smlm_test_sampler_t sampler = sampler_of(1, 256, SMLM_TEST_NO_PAD);
	uint32_t lows = 0, highs = 0;

	smlm_test_open_pad(LINE);
	wait_us(50);
	smlm_test_watch_begin(LINE);
	for (uint32_t i = 0; i < 10; i++) {
		smlm_test_pull(LINE, true);
		wait_us(100);
		lows += smlm_test_pad_high(LINE) ? 0 : 1;
		smlm_test_pull(LINE, false);
		wait_us(100);
		highs += smlm_test_pad_high(LINE) ? 1 : 0;
	}
	smlm_test_say_value("pulled by the program under a GPIOTE channel, of 20 changes",
	    smlm_test_watch_changes());
	smlm_test_watch_end();
	smlm_test_say_value("  low of 10", lows);
	smlm_test_say_value("  high of 10", highs);

	smlm_test_sampler_on(&sampler);
	smlm_test_pull(LINE, true);
	wait_us(100);
	smlm_test_say(smlm_test_pad_high(LINE) ?
	    "pulled by the program under a controller's data in: stays high\r\n" :
	    "pulled by the program under a controller's data in: falls\r\n");
	smlm_test_pull(LINE, false);
	smlm_test_sampler_off();

	test_data_out(CLOCK);
	test_data_out(SMLM_TEST_NO_PAD);
}

/* ------------------------------------------------------------------- pulses */

/*
 * The sample at which a pulse begins, the least of many turns: every turn has that one or
 * the next.
 */
static uint32_t
find_lead(uint32_t period)
{
	const uint32_t bits = bits_of(2 * LEAD_US, period);
	const smlm_test_sampler_t sampler = sampler_of(period, bits, SMLM_TEST_NO_PAD);
	uint32_t least = UINT32_MAX, most = 0;

	smlm_test_open_pad(LINE);
	for (uint32_t i = 0; i < STARTS; i++) {
		uint32_t began;

		wait_us(50 + i);
		smlm_test_pulse_on(LINE, 20, false);
		if (!listen(&sampler, wait_for_end))
			return (0);
		/* High from the first sample on, and then low. */
		if (smlm_pulse_samples_times(samples, 0, bits, 1, times, 2) != 2 ||
		    times[0] != 0) {
			(void)smlm_test_fail("no pulse behind the first samples", i);
			return (0);
		}
		began = times[1];
		least = began < least ? began : least;
		most = began > most ? began : most;
	}
	say_clock(period);
	smlm_test_say(", a pulse begins at the sample ");
	smlm_test_say_number(least);
	smlm_test_say(" to ");
	smlm_test_say_number(most);
	smlm_test_say(" of 50 turns\r\n");
	if (most - least > 1 || most > LEAD_US / period)
		(void)smlm_test_fail("no lead that is known, samples", most);
	return (least > LEAD_US / period ? 0 : least);
}

/*
 * A pulse over a whole turn on the line's own pad, where the sampler hears it, or on the
 * trigger's.  An interrupt for each change says when the pad moved.
 */
static void
test_pulse(uint32_t period, uint32_t ahead, uint32_t pulse, bool trigger)
{
	const smlm_test_sampler_t sampler = sampler_of(period,
	    bits_of(TURN + LEAD_US, period), SMLM_TEST_NO_PAD);
	const uint32_t pad = trigger ? TRIGGER : LINE;
	uint32_t changes, found, from, steps;
	bool ended;

	smlm_test_open_pad(LINE);
	smlm_test_driven_pad(TRIGGER);
	wait_us(50);
	smlm_test_captures_begin(pad, captured, ROOM, true);
	smlm_test_pulse_on(pad, pulse, trigger);
	ended = listen(&sampler, wait_for_end);
	changes = smlm_test_captures_end().interrupts;
	if (!ended)
		return;
	from = smlm_pulse_samples_first(samples, ahead);
	found = smlm_pulse_samples_times(samples, from, from + bits_in_turn(period),
	    period, times, ROOM);
	steps = changes < 2 ? 0 : captured[1] - captured[0];
	say_clock(period);
	smlm_test_say(trigger ? ", the trigger " : ", the line ");
	smlm_test_say_number(pulse);
	smlm_test_say(" us: at the pad ");
	say_steps(steps);
	smlm_test_say(", changes ");
	smlm_test_say_number(changes);
	smlm_test_say(", times ");
	smlm_test_say_number(found);
	smlm_test_say(", the first ");
	smlm_test_say_number(found > 0 ? times[0] : 0);
	smlm_test_say("\r\n");
	if (changes != 2)
		(void)smlm_test_fail("not one pulse at the pad, changes", changes);
	else if (steps + WATCH_STEPS < pulse * SMLM_TEST_STEPS ||
	    steps > (pulse + SLACK) * SMLM_TEST_STEPS)
		(void)smlm_test_fail("a pulse out of the kind's figures", pulse);
	if (trigger ? found != 1 || times[0] != 0 : found != 1 ||
	    apart(times[0] * SMLM_TEST_STEPS, steps) > SLACK * SMLM_TEST_STEPS)
		(void)smlm_test_fail("not recorded as it was", pulse);
}

/* ------------------------------------------------------------------- waves */

static void
add_pair(uint32_t low, uint32_t high)
{
	wave.pairs[wave.count++] = (smlm_test_pair_t){ .low = (uint16_t)low,
	    .high = (uint16_t)high };
	wave.length += low + high;
}

static void
begin_wave(void)
{
	wave.count = 0;
	wave.length = 0;
	add_pair(lead.low, lead.high);
}

/* The shortest stretches that a recorder owes, for a whole reply. */
static void
make_steady_wave(void)
{
	begin_wave();
	for (uint32_t i = 0; i < STEADY; i++)
		add_pair(SHORTEST, SHORTEST);
	add_pair(50, 100);
}

/*
 * A DHT22's answer, by turns of its bits, with the low behind the last.  Its stretches are
 * odd, so that they begin at every place between two samples.
 */
static void
make_dht_wave(void)
{
	begin_wave();
	add_pair(80, 80);
	for (uint32_t i = 0; i < BITS; i++)
		add_pair(51, i % 3 == 0 ? 71 : 27);
	add_pair(50, 100);
}

/* The stretches that are compared: all behind the first low and before the last. */
static uint32_t
stretches(void)
{
	return (2 * wave.count - 3);
}

static uint32_t
stretch(uint32_t which)
{
	const smlm_test_pair_t *const pair = &wave.pairs[(which + 1) / 2];

	return (which % 2 == 0 ? pair->high : pair->low);
}

/*
 * The worst error of a reply, in the unit of its times, of which a microsecond has
 * scale.  The wave's first low can be longer than it is played, by what was before it,
 * so the reply is compared from the first high on, which is its second time or its
 * fourth.  UINT32_MAX where a stretch is missing.
 */
static uint32_t
worst_error(uint32_t (*time_of)(uint32_t which), uint32_t count, uint32_t scale)
{
	uint32_t from = 1, worst = 0;

	if (count > 1 && apart(time_of(1), lead.high * scale) > SLACK * scale)
		from = 3;
	if (count < from + stretches())
		return (UINT32_MAX);
	for (uint32_t i = 0; i < stretches(); i++) {
		const uint32_t error = apart(time_of(from + i), stretch(i) * scale);

		worst = error > worst ? error : worst;
	}
	return (worst);
}

static uint32_t
sampled_time(uint32_t which)
{
	return (times[which]);
}

typedef struct tally {
	uint32_t	turns;
	uint32_t	broken;		/* turns that lack a stretch, or have it wrong */
	uint32_t	worst;		/* error of the others */
	uint32_t	changes;
	uint32_t	lost;
	uint32_t	longest;	/* steps from a handler's entry to its end */
} tally_t;

static void
note_error(tally_t *tally, uint32_t error, uint32_t most)
{
	tally->turns++;
	if (error > most)
		tally->broken++;
	else if (error > tally->worst)
		tally->worst = error;
}

static bool
sample_wave(uint32_t period, bool (*wait)(void), tally_t *tally)
{
	const uint32_t bits = bits_of(wave.length + 1000, period);
	const smlm_test_sampler_t sampler = sampler_of(period, bits, SMLM_TEST_NO_PAD);
	uint32_t found;

	smlm_test_wave_on(LINE, wave.pairs, wave.count);
	if (!listen(&sampler, wait))
		return (false);
	found = smlm_pulse_samples_times(samples, 0, bits, period, times, ROOM);
	note_error(tally, worst_error(sampled_time, found, 1), SLACK);
	return (true);
}

static void
test_sampled_wave(const char *name, uint32_t period, bool (*wait)(void))
{
	tally_t tally = { 0 };

	smlm_test_open_pad(LINE);
	for (uint32_t i = 0; i < TURNS; i++)
		if (!sample_wave(period, wait, &tally))
			return;
	say_clock(period);
	smlm_test_say(name);
	smlm_test_say(wait == wait_at_work ? ", the processor in RAM" : "");
	smlm_test_say(": broken ");
	smlm_test_say_number(tally.broken);
	smlm_test_say(" of ");
	smlm_test_say_number(tally.turns);
	smlm_test_say(" turns, the worst error of the others ");
	smlm_test_say_number(tally.worst);
	smlm_test_say(" us\r\n");
	if (tally.broken > 0)
		(void)smlm_test_fail("replies out of the kind's figures", tally.broken);
}

/* ------------------------------------------------------------- an interrupt a change */

/*
 * The changes as a reply's times.  A pad that was high when the taking began was so for a
 * time that nobody took, behind a first time of 0.
 */
static uint32_t
captured_time(uint32_t which)
{
	const uint32_t before = captured_high ? 2 : 1;

	return (which < before ? 0 :
	    captured[which - before + 1] - captured[which - before]);
}

static void
capture_wave(bool above, tally_t *tally)
{
	smlm_test_captures_t took;
	uint32_t changes, count;

	smlm_test_wave_on(LINE, wave.pairs, wave.count);
	wait_us(20);
	captured_high = smlm_test_pad_high(LINE);
	smlm_test_captures_begin(LINE, captured, ROOM, above);
	smlm_test_wave_start();
	wait_us(wave.length + 200);
	changes = smlm_test_watch_changes();
	took = smlm_test_captures_end();
	smlm_test_wave_off();
	tally->changes += changes;
	tally->lost += changes - took.interrupts;
	tally->longest = took.longest > tally->longest ? took.longest : tally->longest;
	for (uint32_t i = took.interrupts; i < ROOM; i++)
		captured[i] = 0;
	count = took.interrupts < ROOM ? took.interrupts : ROOM;
	note_error(tally, worst_error(captured_time, count + (captured_high ? 1 : 0),
	    SMLM_TEST_STEPS), SLACK * SMLM_TEST_STEPS);
}

static void
say_captures(const tally_t *tally)
{
	smlm_test_say("lost ");
	smlm_test_say_number(tally->lost);
	smlm_test_say(" of ");
	smlm_test_say_number(tally->changes);
	smlm_test_say(" changes, broken ");
	smlm_test_say_number(tally->broken);
	smlm_test_say(" of ");
	smlm_test_say_number(tally->turns);
	smlm_test_say(" turns, the worst error of the others ");
	say_steps(tally->worst);
	smlm_test_say(" us, a handler with what interrupted it ");
	say_steps(tally->longest);
	smlm_test_say(" us at the most\r\n");
}

static void
test_captured_wave(const char *name, bool above)
{
	tally_t tally = { 0 };

	smlm_test_open_pad(LINE);
	for (uint32_t i = 0; i < TURNS; i++)
		capture_wave(above, &tally);
	smlm_test_say(above ? "an interrupt a change, above all" :
	    "an interrupt a change, behind the radio");
	smlm_test_say(name);
	smlm_test_say(": ");
	say_captures(&tally);
}

/* ------------------------------------------------------------------- what it costs */

/* What lies between two turns that the chip itself puts one behind the other. */
static void
test_chain(uint32_t period)
{
	enum { PIECE = 64, PIECES = 16 };
	const smlm_test_sampler_t sampler = sampler_of(period, PIECE * 8, LINE);
	const uint32_t bits = PIECES * PIECE * 8 * period * SMLM_TEST_STEPS;
	uint32_t least = UINT32_MAX, most = 0;

	smlm_test_open_pad(LINE);
	for (uint32_t i = 0; i < PIECE / sizeof(uint32_t); i++)
		samples[i] = UINT32_MAX;
	for (uint32_t i = 0; i < 5; i++) {
		const uint32_t steps = smlm_test_sampler_chain(&sampler, PIECES);

		least = steps < least ? steps : least;
		most = steps > most ? steps : most;
	}
	say_clock(period);
	if (least == 0) {
		smlm_test_say(", pieces one behind the other: they do not end\r\n");
		return;
	}
	smlm_test_say(", 16 pieces of 64 bytes in ");
	say_steps(least);
	smlm_test_say(" to ");
	say_steps(most);
	smlm_test_say(" us, by the bits ");
	say_steps(bits);
	smlm_test_say("\r\n");
}

/* The processor's work at the end of a turn: 84 times that a whole turn's samples have. */
static void
test_decoding(uint32_t period)
{
	const uint32_t bits = bits_in_turn(period);
	const uint32_t words = bits_of(TURN, period) / 32;
	uint32_t least = UINT32_MAX, began, found = 0;

	for (uint32_t i = 0; i < words; i++)
		samples[i] = i * (TIMES + 1) / words % 2 == 0 ? 0 : UINT32_MAX;
	for (uint32_t i = 0; i < 5; i++) {
		uint32_t steps;

		began = smlm_test_steps();
		found = smlm_pulse_samples_times(samples, 0, bits, period, times, TIMES);
		steps = smlm_test_steps() - began;
		least = steps < least ? steps : least;
	}
	say_clock(period);
	smlm_test_say(", a whole turn's samples made ");
	smlm_test_say_number(found);
	smlm_test_say(" times in ");
	say_steps(least);
	smlm_test_say(" us\r\n");
}

/* ------------------------------------------------------------------- the radio */

typedef enum load { REST, SAMPLES_ON, CAPTURES_BEHIND, CAPTURES_ABOVE, LOADS } load_t;

static void
load_once(load_t load, tally_t *tally)
{
	const smlm_test_sampler_t sampler = sampler_of(2, bits_of(TURN, 2),
	    SMLM_TEST_NO_PAD);

	if (load == SAMPLES_ON) {
		tally->turns++;
		smlm_test_pulse_on(LINE, 1000, false);
		(void)listen(&sampler, wait_for_end);
	} else if (load == REST)
		wait_us(1000);
	else
		capture_wave(load == CAPTURES_ABOVE, tally);
}

/* How often the radio went to send in ten seconds, beside turns with no pause. */
static void
test_radio(load_t load)
{
	static const char *const names[LOADS] = {
		[REST] = "at rest",
		[SAMPLES_ON] = "beside the sampler",
		[CAPTURES_BEHIND] = "beside interrupts behind it",
		[CAPTURES_ABOVE] = "beside interrupts above it",
	};
	const smlm_test_radio_t before = smlm_test_radio_now();
	const uint32_t from = smlm_test_radio_sent();
	const uint64_t began = smlm_zephyr_now();
	smlm_test_radio_t after;
	tally_t tally = { 0 };
	uint32_t us, sent;

	smlm_test_open_pad(LINE);
	do
		load_once(load, &tally);
	while ((us = us_since(began)) < WINDOW_US);
	sent = smlm_test_radio_sent() - from;
	after = smlm_test_radio_now();
	smlm_test_say(before.interval == 0 ? "advertising, " : "connected, ");
	smlm_test_say(names[load]);
	smlm_test_say(": sent ");
	smlm_test_say_number(sent);
	smlm_test_say(" times in ");
	smlm_test_say_number(us / 1000);
	smlm_test_say(" ms");
	if (before.interval != 0) {
		smlm_test_say(", events of the connection ");
		smlm_test_say_number(us / before.interval);
		smlm_test_say(" of ");
		smlm_test_say_number(before.interval);
		smlm_test_say(" us");
	}
	if (after.interval != before.interval || after.ends != before.ends)
		smlm_test_say(", the connection changed");
	smlm_test_say(", turns ");
	smlm_test_say_number(tally.turns);
	smlm_test_say("\r\n");
	if (load == CAPTURES_BEHIND || load == CAPTURES_ABOVE) {
		smlm_test_say("  ");
		say_captures(&tally);
	}
}

/* -------------------------------------------------------------------------- a run */

static void
test_waves(void)
{
	make_dht_wave();
	for (uint32_t period = 1; period <= 4; period *= 2)
		test_sampled_wave(", a DHT's answer", period, wait_for_end);
	test_sampled_wave(", a DHT's answer", 2, wait_at_work);
	test_captured_wave(", a DHT's answer", false);
	test_captured_wave(", a DHT's answer", true);
	make_steady_wave();
	for (uint32_t period = 1; period <= 4; period *= 2)
		test_sampled_wave(", stretches of 10 us", period, wait_for_end);
	test_sampled_wave(", stretches of 10 us", 2, wait_at_work);
	test_captured_wave(", stretches of 10 us", false);
	test_captured_wave(", stretches of 10 us", true);
}

static void
run_once(void)
{
	static const uint16_t pulses[] = { 10, 15, 1000, 2000, 20000, LONGEST };

	test_one_pad();
	for (uint32_t period = 1; period <= 2; period++) {
		const uint32_t ahead = find_lead(period);

		for (uint32_t i = 0; i < sizeof(pulses) / sizeof(pulses[0]); i++)
			test_pulse(period, ahead, pulses[i], false);
		test_pulse(period, ahead, 10, true);
		test_pulse(period, ahead, LONGEST, true);
	}
	test_waves();
	test_chain(1);
	test_chain(2);
	test_decoding(1);
	test_decoding(2);
	if (radio)
		for (load_t load = REST; load < LOADS; load++)
			test_radio(load);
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
	smlm_test_pulse_ready();
	radio = smlm_test_radio_on();
	for (uint32_t run = 1;; run++) {
		wait_us(3000000);
		smlm_test_say("\r\nTimed pulses, " SMLM_ZEPHYR_PULSE_SAYS);
		smlm_test_say(radio ? ", beside the radio, run " : ", run ");
		smlm_test_say_number(run);
		smlm_test_say("\r\n");
		smlm_test_failures = 0;
		run_once();
		smlm_test_say(smlm_test_failures > 0 ? "Timed pulses: FAILED\r\n" :
		    "Timed pulses: PASSED, the sampler keeps the kind's figures\r\n");
	}
}
