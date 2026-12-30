/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses, from its entry in a board's table to the two blocks of a
 * Nordic chip, over a model of these: the cases of every driver of a Pulse.line, with the
 * chip's samples at every place beside the pulse; a line with its pulse on its own pad;
 * and what is of a controller that writes memory by itself.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host_waits.h"
#include "pins.h"
#include "pulse_cases.h"
#include "recorder.h"
#include "recorder_model.h"
#include "smlm_zephyr.h"
#include "unit.h"

enum {
	US = 1000,			/* nanoseconds */
	GUARD = 16,
	GUARD_BYTE = 0xa5,
	EXCHANGE = SMLM_KINDS_OPERATION_Pulse_line_exchange,
	ANSWER = SMLM_KINDS_OPERATION_Pulse_line_answer,
	/* What a turn may last behind its time: less than a tenth of a millisecond. */
	END_US = 100,
	SECOND = 1000000000
};

/* Pads of port P1, which the nRF54L15's blocks reach, and one of P0, which they do not. */
static const uint32_t pads[PULSE_LINES] = { 43, 40 };
/* The lines' triggers in each wiring; the second has a line that pulses its own pad. */
static const uint32_t wirings[][PULSE_LINES] = { { 44, 47 }, { 43, 47 } };
static const uint32_t *triggers = wirings[0];
enum { FAR_PAD = 4 };

/* The table of the test: the lines' pads, their triggers', and two for the check. */
static const smlm_device_t table[] = {
	{ .state = SMLM_NUMBER_STATE(43) }, { .state = SMLM_NUMBER_STATE(40) },
	{ .state = SMLM_NUMBER_STATE(44) }, { .state = SMLM_NUMBER_STATE(47) },
	{ .state = SMLM_NUMBER_STATE(FAR_PAD) }, { .state = SMLM_NUMBER_STATE(CHANNEL_PAD) },
};
enum { FIRST_TRIGGER = PULSE_LINES, FAR = 2 * PULSE_LINES, CHANNEL };
const smlm_board_t smlm_board = { .devices = table,
    .device_count = sizeof(table) / sizeof(table[0]) };

static const smlm_device_t recorders[] = { SMLM_ZEPHYR_RECORDER_ENTRY(0) };

static smlm_pulse_wire_t wire;

/* As the arena has them, in as many bytes as the entry asks for. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t bytes[GUARD + sizeof(smlm_zephyr_timed_line_t) +
	    GUARD];
} places[PULSE_LINES];

static uint64_t moment;			/* the last turn's */

static void *
place_of(uint32_t line)
{
	return (places[line].bytes + GUARD);
}

static bool
guards_stand(void)
{
	const size_t size = recorders->storage.fixed;

	for (uint32_t i = 0; i < PULSE_LINES; i++)
		for (size_t at = 0; at < sizeof(places[i].bytes); at++)
			if ((at < GUARD || at >= GUARD + size) &&
			    places[i].bytes[at] != GUARD_BYTE)
				return (false);
	return (true);
}

/* ------------------------------------------------------------ what the cases play */

static bool
part_pulls(uint32_t pad, uint64_t at, uint64_t *until)
{
	const uint32_t line = smlm_pulse_wire_line(&wire, pad);
	const smlm_pulse_play_t *const play = &wire.plays[line % PULSE_LINES];
	uint32_t changes = 0;

	if (line == PULSE_LINES || recorder_model.moment > at)
		*until = recorder_model.moment;
	if (line == PULSE_LINES)
		return (false);
	while (changes < play->count && recorder_model.moment +
	    (uint64_t)play->at[changes] * US <= at)
		changes++;
	if (recorder_model.moment <= at)
		*until = changes < play->count ? recorder_model.moment +
		    (uint64_t)play->at[changes] * US : RECORDER_MODEL_NEVER;
	return (changes % 2 == (play->high ? 1 : 0));
}

/* A trigger is driven both ways, and a line's own pad pulled low and let go. */
static void
pulse_moves(uint32_t pad, bool high, uint64_t at)
{
	const bool own = smlm_pulse_wire_line(&wire, pad) < PULSE_LINES;

	smlm_pulse_wire_set(&wire, pad, !high ? PULSE_LOW : own ? PULSE_LET_GO :
	    PULSE_HIGH, at / US);
}

static bool
at_work(void)
{
	return (smlm_zephyr_recorder_unit.first != NULL);
}

static void
play(uint32_t until)
{
	const uint64_t time = recorder_model.moment + (uint64_t)until * US;

	recorder_model_pass_to(time < recorder_model.ends ? time : recorder_model.ends);
}

/*
 * The turn goes on to its last sample, behind which its handler runs.  What it lasts
 * behind its time is held to a bound of its own and is no part of what the case is told.
 */
static uint32_t
finish(void)
{
	uint32_t lasted;

	moment = recorder_model.moment;
	recorder_model_pass_to(recorder_model.ends);
	lasted = (uint32_t)((recorder_model.now - moment) / US);
	recorder_model.held = false;
	recorder_model_interrupts();
	recorder_model.held = true;
	return (lasted < SMLM_PULSE_TURN ? lasted : lasted > SMLM_PULSE_TURN + END_US ?
	    UINT32_MAX : SMLM_PULSE_TURN);
}

static bool
lose(void)
{
	recorder_model.cut = true;
	(void)finish();
	return (true);
}

/* A line for a new engine, with the entry of its trigger by its place, or SMLM_NONE. */
static void
configure(uint32_t line, uint32_t trigger)
{
	const int64_t values[SMLM_KINDS_PARAMETERS_Pulse_line] = {
		[SMLM_KINDS_PARAMETER_Pulse_line_line] = line,
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = trigger,
	};

	smlm_zephyr_recorder_ready[line].signaled = 0;
	memset(places[line].bytes, GUARD_BYTE, sizeof(places[line].bytes));
	memset(place_of(line), 0, recorders->storage.fixed);
	recorders->configure(recorders->state, &smlm_zephyr_recorder_ready[line],
	    place_of(line), values, NULL, SMLM_KINDS_END_Pulse_line_finish);
}

static int32_t phase;

/* The chip anew, once the turns of the last run have ended. */
static void
begin(void)
{
	for (uint32_t i = 0; i < PULSE_LINES && at_work(); i++)
		(void)finish();
	if (at_work()) {
		puts("a turn of the last run never ended");
		exit(EXIT_FAILURE);
	}
	recorder_model_reset();
	recorder_model.held = true;
	recorder_model.phase = phase;
}

static void
renew(void)
{
	begin();
	recorder_model.pulls = part_pulls;
	recorder_model.moves = pulse_moves;
	wire = (smlm_pulse_wire_t){ .ready = smlm_zephyr_recorder_ready };
	memcpy(wire.pads, pads, sizeof(pads));
	memcpy(wire.triggers, triggers, sizeof(wire.triggers));
	for (uint32_t i = 0; i < PULSE_LINES; i++) {
		const bool own = smlm_pulse_wire_on_itself(&wire, i);

		configure(i, own ? SMLM_NONE : FIRST_TRIGGER + i);
		if (recorder_model_let_go(pads[i]))
			smlm_pulse_wire_set(&wire, pads[i], PULSE_LET_GO, 0);
		if (!own && recorder_model_driven_low(triggers[i]))
			smlm_pulse_wire_set(&wire, triggers[i], PULSE_LOW, 0);
	}
}

static void
run_cases(smlm_unit_t *unit)
{
	const smlm_pulse_t under_test = { .device = recorders,
	    .lines = { place_of(0), place_of(1) }, .whole_turns = true, .wire = &wire,
	    .renew = renew, .at_work = at_work, .play = play, .finish = finish,
	    .lose = lose };
	/* The known sample just behind the edge, far behind it, and just before it. */
	static const int32_t phases[] = { 0, 1900, -100 };

	for (uint32_t i = 0; i < SMLM_PULSE_CASES; i++) {
		const smlm_pulse_case_t *const c = &smlm_pulse_cases[i];

		for (uint32_t seed = 1; seed <= 3; seed++) {
			uint32_t line;

			phase = phases[seed - 1];
			line = c->run(&under_test, seed);
			if (line != 0) {
				smlm_unit_fail(unit, "pulse_cases.c", (int)line, c->name);
				printf("the wire: %s\n", smlm_pulse_breach_name(wire.breach));
				return;
			}
			SMLM_CHECK(unit, guards_stand());
#ifdef CONFIG_SOC_SERIES_NRF54L
			/* A turn asks for the clock and gives it back. */
			SMLM_CHECK_EQ(unit, recorder_model.latency, at_work() ? 1 : 0);
#endif
		}
	}
}

static void
test_cases(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < sizeof(wirings) / sizeof(wirings[0]); i++) {
		triggers = wirings[i];
		run_cases(unit);
	}
	triggers = wirings[0];
}

/* --------------------------------------------------------------- one line and its room */

static void
turn_of(uint32_t line, uint32_t pulse, uint32_t count)
{
	(void)recorders->calls[EXCHANGE](place_of(line), pulse, count, 0);
	(void)finish();
}

static uint32_t
time_of(const smlm_lent_t *lent, uint32_t which)
{
	return (lent->bytes[2 * which] | (uint32_t)lent->bytes[2 * which + 1] << 8);
}

static uint64_t answers_from;		/* the end of the pulse, as a part sees it */

/* A part that answers a pulse on the line's own pad: 80 us high, 40 low and 60 high. */
static bool
answer_pulls(uint32_t pad, uint64_t at, uint64_t *until)
{
	const uint64_t low = recorder_model.moment + answers_from + 80 * US;

	(void)pad;
	*until = at < low ? low : at < low + 40 * US ? low + 40 * US : RECORDER_MODEL_NEVER;
	return (at >= low && at < low + 40 * US);
}

/* A pulse on the line's own pad is what the reply begins with, never a time of 0. */
static void
test_own_pad(smlm_unit_t *unit)
{
	static const uint32_t pulses[] = { 10, 11, 2000, 20001, SMLM_PULSE_LONGEST };

	for (phase = -1900; phase < 2000; phase += 700)
		for (uint32_t i = 0; i < sizeof(pulses) / sizeof(pulses[0]); i++) {
			const uint32_t longer = (pulses[i] + 1) / 2 * 2;
			const uint32_t count = pulses[i] == SMLM_PULSE_LONGEST ? 1 : 3;
			smlm_lent_t lent = { 0 };

			begin();
			recorder_model.pulls = answer_pulls;
			answers_from = (uint64_t)longer * US;
			configure(0, SMLM_NONE);
			SMLM_CHECK(unit, recorder_model_let_go(pads[0]));
			turn_of(0, pulses[i], 4);
			SMLM_CHECK(unit, recorder_model_let_go(pads[0]));
			SMLM_CHECK(unit, recorders->scopes[ANSWER].open(place_of(0), 0, 0, 0,
			    &lent) == 0);
			if (lent.length != 2 * count) {
				SMLM_CHECK_EQ(unit, (uint32_t)lent.length, 2 * count);
				return;
			}
			SMLM_CHECK(unit, time_of(&lent, 0) >= longer - 2 &&
			    time_of(&lent, 0) <= longer + 2);
			if (count > 1) {
				SMLM_CHECK(unit, time_of(&lent, 1) >= 78 &&
				    time_of(&lent, 1) <= 82);
				SMLM_CHECK(unit, time_of(&lent, 2) >= 38 &&
				    time_of(&lent, 2) <= 42);
			}
		}
	phase = 0;
}

/* The samples go behind the line's room, in its place, and nowhere else. */
static void
test_memory(smlm_unit_t *unit)
{
	const uint8_t *place = place_of(1);

	renew();
	turn_of(1, 10, SMLM_PULSE_TIMES);
	SMLM_CHECK(unit, recorder_model.from >= place + sizeof(smlm_pulse_line_t) &&
	    recorder_model.from + recorder_model.bytes <= place + recorders->storage.fixed);
	SMLM_CHECK(unit, guards_stand());
}

/* One interrupt that begins a turn and one that ends it, and none for a change. */
static void
test_interrupts(smlm_unit_t *unit)
{
	renew();
	wire.plays[0] = (smlm_pulse_play_t){ .count = 3, .at = { 50, 90, 130 } };
	turn_of(0, 10, 2);
	SMLM_CHECK_EQ(unit, recorder_model.interrupts, 2);
}

/* An interrupt that stays pending is no end, before a turn, in one or behind it. */
static void
test_pending(smlm_unit_t *unit)
{
	renew();
	smlm_zephyr_recorder_event();
	SMLM_CHECK(unit, !at_work());
	(void)recorders->calls[EXCHANGE](place_of(0), 10, 2, 0);
	play(100);
	smlm_zephyr_recorder_event();
	SMLM_CHECK(unit, at_work() && smlm_zephyr_recorder_ready[0].signaled == 0);
	(void)finish();
	smlm_zephyr_recorder_event();
	SMLM_CHECK(unit, !at_work() && smlm_zephyr_recorder_ready[0].signaled == 1);
}

/* The host that waits for the quiet of a turn. */
static smlm_host_waits_t host = { .quiet = smlm_zephyr_recorder_quiet };

static void
rung(void)
{
	(void)smlm_host_reads(&host);
}

/*
 * The programs end in the middle of a turn, and one of an exchange that waits.  Until the
 * controller is at rest the port is not quiet, and nobody has the memory.
 */
static void
test_given_up(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK(unit, smlm_zephyr_recorder_quiet());
	(void)recorders->calls[EXCHANGE](place_of(0), 10, 2, 0);
	(void)recorders->calls[EXCHANGE](place_of(1), 10, 2, 0);
	play(5);
	for (uint32_t i = 0; i < PULSE_LINES; i++)
		recorders->reset(place_of(i), SMLM_KINDS_END_Pulse_line_finish);
	recorder_model_rung = rung;
	SMLM_CHECK(unit, !smlm_host_reads(&host));
	for (uint32_t at = 5; at < SMLM_PULSE_TURN; at += 5000) {
		play(at);
		SMLM_CHECK(unit, !smlm_zephyr_recorder_quiet());
	}
	recorder_model_pass_to(recorder_model.ends);
	SMLM_CHECK(unit, !recorder_model_settled() && !smlm_zephyr_recorder_quiet());
	(void)finish();
	SMLM_CHECK(unit, recorder_model_settled() && host.knows);
	/* The one that waited never began. */
	SMLM_CHECK(unit, recorder_model.from < (uint8_t *)place_of(1));
	memset(places, GUARD_BYTE, sizeof(places));
	recorder_model_pass_to(recorder_model.now + SECOND);
	for (uint32_t i = 0; i < PULSE_LINES; i++)
		for (size_t at = 0; at < sizeof(places[i].bytes); at++)
			if (places[i].bytes[at] != GUARD_BYTE) {
				SMLM_CHECK(unit, false);
				return;
			}
}

/* A turn that does not end is told of from a second on, and no other is. */
static void
test_turn_stands(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK(unit, !smlm_zephyr_recorder_stands());
	turn_of(0, 10, 2);
	recorder_model_pass_to(recorder_model.now + SECOND + SECOND);
	SMLM_CHECK(unit, !smlm_zephyr_recorder_stands());
	(void)recorders->calls[EXCHANGE](place_of(1), 10, 2, 0);
	recorder_model_pass_to(recorder_model.now + SECOND / 10 * 9);
	SMLM_CHECK(unit, !smlm_zephyr_recorder_stands());
	recorder_model_pass_to(recorder_model.now + SECOND / 5);
	SMLM_CHECK(unit, smlm_zephyr_recorder_stands() && !smlm_zephyr_recorder_quiet());
	(void)finish();
	SMLM_CHECK(unit, !smlm_zephyr_recorder_stands());
}

/* ------------------------------------------------------------------- the unit's check */

static void
binding_of(const void *of, uint32_t index, smlm_unit_binding_t *out)
{
	const int64_t (*const each)[SMLM_KINDS_PARAMETERS_Pulse_line] = of;

	*out = (smlm_unit_binding_t){ .parameters = each[index] };
}

static uint32_t
check(uint32_t line, uint32_t trigger, uint32_t *index)
{
	const int64_t each[2][SMLM_KINDS_PARAMETERS_Pulse_line] = {
		{ [SMLM_KINDS_PARAMETER_Pulse_line_line] = 0,
		    [SMLM_KINDS_PARAMETER_Pulse_line_trigger] = FIRST_TRIGGER },
		{ [SMLM_KINDS_PARAMETER_Pulse_line_line] = line,
		    [SMLM_KINDS_PARAMETER_Pulse_line_trigger] = trigger },
	};
	const smlm_unit_bindings_t bindings = { .count = 2, .at = binding_of, .of = each };

	return (smlm_zephyr_recorder_check(&bindings, index));
}

/* A pad that the blocks do not reach, or that a PWM channel holds, is no line's. */
static void
test_check(smlm_unit_t *unit)
{
	uint32_t index = UINT32_MAX;
	const uint32_t far = smlm_zephyr_pulse_reaches(FAR_PAD) ? 0 :
	    SMLM_ZEPHYR_PULSE_PAD_NOT_REACHED;

	SMLM_CHECK_EQ(unit, check(1, FIRST_TRIGGER + 1, &index), 0);
	SMLM_CHECK_EQ(unit, index, UINT32_MAX);
	SMLM_CHECK_EQ(unit, check(1, CHANNEL, &index), SMLM_ZEPHYR_PULSE_PAD_NOT_REACHED);
	SMLM_CHECK_EQ(unit, index, 1);
	SMLM_CHECK_EQ(unit, check(FAR, FIRST_TRIGGER + 1, &index), far);
	SMLM_CHECK_EQ(unit, check(1, FAR, &index), far);
	SMLM_CHECK_EQ(unit, check(1, SMLM_NONE, &index), 0);
	SMLM_CHECK_EQ(unit, check(FAR, SMLM_NONE, &index), far);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_cases),
	SMLM_UNIT_CASE(test_own_pad),
	SMLM_UNIT_CASE(test_memory),
	SMLM_UNIT_CASE(test_interrupts),
	SMLM_UNIT_CASE(test_pending),
	SMLM_UNIT_CASE(test_given_up),
	SMLM_UNIT_CASE(test_turn_stands),
	SMLM_UNIT_CASE(test_check),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
