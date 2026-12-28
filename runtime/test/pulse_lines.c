/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Timed lines: the cases of every driver of a Pulse.line, over the driver of every port
 * with a recorder that the test plays, and over the generated fake, whose script is what
 * that driver answers; what the driver copies; and a recorder that is not to be trusted.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pulse.h"
#include "pulse_cases.h"
#include "smlm_fake.h"
#include "smlm_kinds.h"
#include "smlm_kinds_fake.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* ------------------------------------------------------------ the recorder */

/*
 * The pads of each line, by their entries in a board's table, and the lines' triggers in
 * each wiring, of which the second has a line that pulses its own pad.
 */
static const uint32_t pads[PULSE_LINES] = { 9, 4 };
static const uint32_t wirings[][PULSE_LINES] = { { 2, 7 }, { 9, 7 } };
static const uint32_t *triggers = wirings[0];

static const smlm_bus_driver_t recorder;
static smlm_bus_t unit_of_lines;
static smlm_pulse_wire_t wire;

/* What a recorder holds; its times are microseconds since the turn began. */
static struct {
	const smlm_pulse_line_t	*at;	/* the line of the turn, or null */
	smlm_pulse_play_t	 seen;		/* at its pad, in the turn */
	uint32_t		 length;	/* of the pulse */
	uint32_t		 asked;
	uint32_t		 elapsed;
	uint32_t		 kept;		/* times, so far */
	uint32_t		 stretch;	/* when the one under way began */
	uint32_t		 changes;	/* of the pad's that are over */
	uint32_t		 ended;		/* when the last of the two below did */
	bool			 pulsing;
	bool			 recording;
	uint64_t		 now;		/* when the turn began */
	bool			 locked;
	const void		*written;	/* where its first time went */
} work;

static void
attach(smlm_pulse_line_t *line)
{
#ifndef TEST_PULSE_SEED_PULL_LEFT_OUT
	/* Left out by a seeded fault: the pad floats while nothing drives it. */
	smlm_pulse_wire_set(&wire, line->client.part, PULSE_LET_GO, work.now);
#endif
	if (line->played != line->client.part)
		smlm_pulse_wire_set(&wire, line->played, PULSE_LOW, work.now);
}

/* The pulse of the turn begins or ends on the pad that it is played on. */
static void
pulse(bool begins, uint64_t at)
{
	const uint32_t pad = work.at->played;

#ifndef TEST_PULSE_SEED_OWN_PAD_DRIVEN_HIGH
	if (pad == work.at->client.part) {
		smlm_pulse_wire_set(&wire, pad, begins ? PULSE_LOW : PULSE_LET_GO, at);
		return;
	}
#else
	/* Seeded fault: a line's own pad is driven as a trigger is. */
#endif
	smlm_pulse_wire_set(&wire, pad, begins ? PULSE_HIGH : PULSE_LOW, at);
}

static void
start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	const uint32_t line = smlm_pulse_wire_line(&wire, client->part);

	/* Two turns at one time, or one that overruns: no hardware can. */
	if (unit != &unit_of_lines || work.at != NULL ||
	    client->count != sizeof(uint16_t))
		abort();
	work.at = (const smlm_pulse_line_t *)client;
	work.length = smlm_pulse_length(client);
	work.asked = smlm_pulse_asked(client);
	work.elapsed = work.kept = work.stretch = work.changes = work.ended = 0;
	work.recording = work.asked > 0;
	work.pulsing = work.length > 0;
#ifndef TEST_PULSE_SEED_OWN_PULSE_UNHEARD
	if (line < PULSE_LINES)
		work.seen = smlm_pulse_wire_seen(&wire, line, work.length,
		    &wire.plays[line]);
#else
	/* Seeded fault: what is recorded is the part alone. */
	work.seen = wire.plays[line];
#endif
#ifdef TEST_PULSE_SEED_BOTH_TRIGGERS
	/* Seeded fault: every part gets the pulse, this line's the last. */
	for (uint32_t i = 0; work.pulsing && i < PULSE_LINES; i++)
		smlm_pulse_wire_set(&wire, triggers[i], PULSE_HIGH, work.now);
#endif
	if (work.pulsing)
		pulse(true, work.now);
}

/* The turn lasts until both the pulse and the recording have ended. */
static void
lasts_until(uint32_t at)
{
	if (work.ended < at)
		work.ended = at;
}

static void
end_pulse(uint32_t at)
{
	if (!work.pulsing)
		return;
	pulse(false, work.now + at);
	work.pulsing = false;
	lasts_until(at);
}

static void
end_recording(uint32_t at)
{
	work.recording = false;
	lasts_until(at);
#ifdef TEST_PULSE_SEED_ENDS_WITH_THE_REPLY
	/* Seeded fault: a pulse that still plays when the recording ends is cut. */
	if (at < work.length)
		end_pulse(at);
#endif
#ifdef TEST_PULSE_SEED_WHOLE_REPLY_WAITS
	/* Seeded fault: the turn has its whole time, though nothing is missing. */
	lasts_until(SMLM_PULSE_TURN);
#endif
}

#ifdef TEST_PULSE_SEED_ABORT_CUTS
/* Seeded fault: the pulse of a holder that has ended goes no further. */
static void
cut(smlm_bus_t *unit)
{
	(void)unit;
	end_pulse(work.elapsed);
}
#define	ABORT	cut
#else
#define	ABORT	smlm_bus_no_abort
#endif

static uint32_t
lock(smlm_bus_t *unit)
{
	(void)unit;
	if (work.locked)
		abort();
	work.locked = true;
	return (0);
}

static void
unlock(smlm_bus_t *unit, uint32_t before)
{
	(void)unit;
	(void)before;
	work.locked = false;
}

static const smlm_bus_driver_t recorder = { .start = start,
	.abort = ABORT, .alarm = smlm_bus_no_alarm, .lock = lock,
	.unlock = unlock };

/* The stretch that is under way ends and is a time of the reply. */
static void
keep_time(uint32_t at)
{
	uint8_t *room = work.at->client.bytes;
	uint32_t time = at - work.stretch;

	if (work.kept == 0)
		work.written = room;
	room[2 * work.kept] = (uint8_t)time;
	room[2 * work.kept + 1] = (uint8_t)(time >> 8);
	work.kept++;
	work.stretch = at;
#ifdef TEST_PULSE_SEED_WRITES_BEHIND_THE_REPLY
	/* Seeded fault: a mark behind the times that were asked for. */
	if (work.kept == work.asked)
		memset(&room[2 * work.kept], 0xff, 2);
#endif
	if (work.kept == work.asked)
		end_recording(at);
}

/* When the line's pad changes next, one that is high at once at 0. */
static uint32_t
next_change(void)
{
	const smlm_pulse_play_t *play = &work.seen;
	uint32_t at = work.changes;

#ifdef TEST_PULSE_SEED_TRIGGER_RECORDED
	/* Seeded fault: the pad that is listened to is the trigger's. */
	return (at == 0 ? 0 : at == 1 ? work.length : UINT32_MAX);
#endif
#ifndef TEST_PULSE_SEED_HIGH_UNSEEN
	/* Left out by a seeded fault: the level at the start is taken for low. */
	if (play->high && at == 0)
		return (0);
	if (play->high)
		at--;
#endif
	return (at < play->count ? play->at[at] : UINT32_MAX);
}

/* When the recording ends, however few times it has. */
static uint32_t
turn_end(void)
{
#ifdef TEST_PULSE_SEED_TIMED_FROM_THE_PULSES_END
	/* Seeded fault: the turn's time is counted from there. */
	return (work.length + SMLM_PULSE_TURN);
#else
	return (SMLM_PULSE_TURN);
#endif
}

/* ----------------------------------------------------- as a case plays it */

static bool
at_work(void)
{
	return (work.at != NULL);
}

static void
play(uint32_t until)
{
	while (work.recording && next_change() <= until &&
	    next_change() <= turn_end()) {
		const uint32_t at = next_change();

		if (work.pulsing && work.length <= at)
			end_pulse(work.length);
		work.elapsed = at;
		keep_time(at);
		work.changes++;
	}
	if (work.recording && until >= turn_end()) {
#ifdef TEST_PULSE_SEED_UNDER_WAY_REPORTED
		/* Seeded fault: the stretch that the turn's end cut is a time. */
		keep_time(turn_end());
#endif
		end_recording(turn_end());
	}
	if (work.pulsing && work.length <= until)
		end_pulse(work.length);
	if (work.elapsed < until)
		work.elapsed = until;
}

/* The turn is over, but for its report. */
static void
report(uint32_t times)
{
	work.now += work.ended + 1;
	work.at = NULL;
	smlm_pulse_report(&unit_of_lines, times);
}

static uint32_t
finish(void)
{
	uint32_t times, ended;

#ifdef TEST_PULSE_SEED_REPORTED_IN_THE_PULSE
	/* Seeded fault: the line is told of a whole reply while its pulse plays. */
	play(work.length - 1);
	if (work.pulsing && !work.recording)
		smlm_device_ready(work.at->client.ready);
#endif
	play(UINT32_MAX);
	times = work.kept;
#ifdef TEST_PULSE_SEED_ASKED_REPORTED
	/* Seeded fault: the length of the reply is what was asked for. */
	times = work.asked;
#endif
	ended = work.ended;
	report(times);
	return (ended);
}

static bool
lose(void)
{
	if (!work.recording)
		return (false);
	work.recording = false;
	play(UINT32_MAX);
	report(SMLM_PULSE_LOST);
	return (true);
}

/* -------------------------------------------------------- places of storage */

/* What stands before a place and behind it, which nobody writes. */
enum { GUARD = 16, GUARD_BYTE = 0xA5 };

typedef struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t before[GUARD];
	alignas(SMLM_ARENA_ALIGN) smlm_pulse_line_t line;
	uint8_t behind[GUARD];
} place_t;

static place_t places[PULSE_LINES];

/* Makes the places, their storage all zero, as a load does. */
static void
clear_places(void)
{
	memset(places, GUARD_BYTE, sizeof(places));
	for (uint32_t i = 0; i < PULSE_LINES; i++)
		memset(&places[i].line, 0, sizeof(places[i].line));
}

/*
 * Nothing was written but the room and the state in front of it: neither around the
 * place, nor in what the state's own size leaves of it behind the room, nor over the
 * pad of the pulse, the word before the room.
 */
static bool
guards_stand(void)
{
	const size_t behind_room = offsetof(smlm_pulse_line_t, room) +
	    SMLM_PULSE_TIMES * sizeof(uint16_t);

	for (uint32_t i = 0; i < PULSE_LINES; i++) {
		const place_t *place = &places[i];
		const uint8_t *storage = (const uint8_t *)&place->line;

		if (place->line.played != triggers[i])
			return (false);
		for (size_t at = behind_room; at < sizeof(place->line); at++)
			if (storage[at] != 0)
				return (false);
		for (uint32_t at = 0; at < GUARD; at++)
			if (place->before[at] != GUARD_BYTE ||
			    place->behind[at] != GUARD_BYTE)
				return (false);
	}
	return (true);
}

/* ------------------------------------------------------ the generated fake */

/*
 * A line behind the fake: the driver answers first, and the fake is handed that as the
 * next step of its script, so what a case sees is the fake's.
 */
typedef struct {
	smlm_fake_t		fake;
	smlm_fake_answer_t	step;
	void			*driven;
} faked_t;

static faked_t faked[PULSE_LINES];

/* The fake's script is that one step. */
static void
foresee(faked_t *line, uint32_t operation, uint64_t answer)
{
	line->step.operation = operation;
	line->step.words = answer;
	line->fake.script = &line->step;
	line->fake.steps = 1;
	line->fake.taken = 0;
}

static uint64_t
faked_exchange(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	enum { EXCHANGE = SMLM_KINDS_OPERATION_Pulse_line_exchange };
	faked_t *line = state;

	line->step.lent = (smlm_lent_t){ .length = 0 };
	foresee(line, EXCHANGE, smlm_pulse_calls[EXCHANGE](line->driven, first,
	    second, third));
	return (smlm_kinds_fake_Pulse_line[EXCHANGE](&line->fake, first, second,
	    third));
}

enum { ANSWER = SMLM_KINDS_OPERATION_Pulse_line_answer };

static uint64_t
open_faked(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	faked_t *line = state;

	line->step.lent = (smlm_lent_t){ .length = 0 };
	foresee(line, ANSWER, smlm_pulse_scopes[ANSWER].open(line->driven, first,
	    second, third, &line->step.lent));
	return (smlm_kinds_fakescopes_Pulse_line[ANSWER].open(&line->fake, first,
	    second, third, lent));
}

static void
close_faked(void *state, uint32_t count)
{
	faked_t *line = state;

	smlm_kinds_fakescopes_Pulse_line[ANSWER].close(&line->fake, count);
	smlm_pulse_scopes[ANSWER].close(line->driven, count);
}

static void
reset_faked(void *state, uint32_t end)
{
	faked_t *line = state;

	smlm_fake_reset(&line->fake, end);
	smlm_bus_reset(line->driven, end);
}

static smlm_kinds_calls_Pulse_line_t faked_calls = {
	[SMLM_KINDS_OPERATION_Pulse_line_exchange] = faked_exchange };
static smlm_kinds_scopes_Pulse_line_t faked_scopes = {
	[ANSWER] = { .open = open_faked, .close = close_faked } };

/* --------------------------------------------------------------- the tests */

static smlm_ready_t ready[PULSE_LINES];
static const smlm_device_t recorders = SMLM_PULSE_ENTRY(0, "PULSES",
    &unit_of_lines, attach, PULSE_LINES, ready);

/* The openings and closes of every fake that no script foresaw. */
static uint32_t strays;

/*
 * The values of a binding are lent for the configuration alone, and written over behind
 * it.
 */
static void
configure_line(uint32_t line)
{
	int64_t values[SMLM_KINDS_PARAMETERS_Pulse_line] = {
		[SMLM_KINDS_PARAMETER_Pulse_line_line] = pads[line],
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] =
		    triggers[line] == pads[line] ? SMLM_NONE : triggers[line],
	};

	recorders.configure(recorders.state, &ready[line], &places[line].line,
	    values, NULL, SMLM_KINDS_END_Pulse_line_finish);
	memset(values, GUARD_BYTE, sizeof(values));
}

static void
renew(void)
{
	memset(&work, 0, sizeof(work));
	memset(ready, 0, sizeof(ready));
	unit_of_lines = (smlm_bus_t)SMLM_BUS_UNTIMED(&recorder);
	wire = (smlm_pulse_wire_t){ .ready = ready };
	memcpy(wire.pads, pads, sizeof(pads));
	memcpy(wire.triggers, triggers, sizeof(wire.triggers));
	clear_places();
	for (uint32_t i = 0; i < PULSE_LINES; i++) {
		strays += faked[i].fake.strays;
		faked[i] = (faked_t){ .driven = &places[i].line };
		configure_line(i);
	}
}

#ifdef TEST_PULSE_SEED_WAITING_KEPT
/* Seeded fault: a holder's end leaves its waiting exchange in line. */
static void
reset_running(void *state, uint32_t end)
{
	const smlm_bus_client_t *client = state;

	if (client->state != SMLM_BUS_WAITING)
		smlm_bus_reset(state, end);
}
#endif

/* Runs the cases in one wiring, the random one by seeds. */
static void
run_wired(smlm_unit_t *unit, bool through_the_fake)
{
	smlm_device_t scripted = recorders;
	smlm_pulse_t under_test = { .device = &scripted, .wire = &wire,
	    .renew = renew, .at_work = at_work, .play = play, .finish = finish,
	    .lose = lose };

#ifdef TEST_PULSE_SEED_WAITING_KEPT
	scripted.reset = reset_running;
#endif
	if (through_the_fake) {
		scripted.calls = faked_calls;
		scripted.scopes = faked_scopes;
		scripted.reset = reset_faked;
	}
	for (uint32_t line = 0; line < PULSE_LINES; line++)
		under_test.lines[line] = through_the_fake ?
		    (void *)&faked[line] : &places[line].line;
	for (uint32_t i = 0; i < SMLM_PULSE_CASES; i++) {
		const smlm_pulse_case_t *c = &smlm_pulse_cases[i];

		for (uint32_t seed = 1; seed <= 20; seed++) {
			const uint32_t line = c->run(&under_test, seed);

			if (line != 0) {
				smlm_unit_fail(unit, "pulse_cases.c", (int)line,
				    c->name);
				printf("the wire: %s\n",
				    smlm_pulse_breach_name(wire.breach));
			}
			SMLM_CHECK_EQ(unit, line, 0);
			SMLM_CHECK(unit, guards_stand());
			renew();
			SMLM_CHECK_EQ(unit, strays, 0);
		}
	}
}

static void
run_cases(smlm_unit_t *unit, bool through_the_fake)
{
	for (uint32_t i = 0; i < COUNT(wirings); i++) {
		triggers = wirings[i];
		run_wired(unit, through_the_fake);
	}
	triggers = wirings[0];
}

static void
test_driver(smlm_unit_t *unit)
{
	run_cases(unit, false);
}

static void
test_fake(smlm_unit_t *unit)
{
	run_cases(unit, true);
}

/* One exchange of a line, whose part changes its pad without end. */
static void
run_noisy_turn(smlm_unit_t *unit, uint32_t line, uint32_t count)
{
	smlm_pulse_play_t *noise = &wire.plays[line];

	noise->count = PULSE_CHANGES_MOST;
	for (uint32_t i = 0; i < PULSE_CHANGES_MOST; i++)
		noise->at[i] = (i + 1) * 12;
	SMLM_CHECK(unit, smlm_pulse_calls[SMLM_KINDS_OPERATION_Pulse_line_exchange](
	    &places[line].line, 10, count, 0) == 0);
	(void)finish();
}

/*
 * No byte of a reply is moved: the recorder is handed the room of the line's place, and
 * where it wrote a time the reply is lent.
 */
static void
test_nothing_copied(smlm_unit_t *unit)
{
	const uint32_t counts[] = { 1, SMLM_PULSE_TIMES };
	const smlm_scope_t *answer = &smlm_pulse_scopes[ANSWER];
	smlm_pulse_line_t *line = &places[0].line;
	smlm_lent_t lent;

	for (uint32_t i = 0; i < COUNT(counts); i++) {
		renew();
		run_noisy_turn(unit, 0, counts[i]);
		SMLM_CHECK(unit, work.written == line->room);
		SMLM_CHECK(unit, answer->open(line, 0, 0, 0, &lent) == 0);
		SMLM_CHECK(unit, lent.bytes == (const uint8_t *)line->room);
		SMLM_CHECK(unit, lent.length == counts[i] * sizeof(uint16_t));
		answer->close(line, lent.length);
	}
}

/*
 * A recorder that reports more times than were asked for lends nobody the times of the
 * line's last holder, which lie behind this turn's: the reply is lost.
 */
static void
test_report_beyond_asked(smlm_unit_t *unit)
{
	const uint32_t told[] = { 3, SMLM_PULSE_TIMES, SMLM_PULSE_TIMES + 1,
	    UINT32_MAX / 2 + 2, SMLM_PULSE_LOST };
	const smlm_scope_t *answer = &smlm_pulse_scopes[ANSWER];
	smlm_pulse_line_t *line = &places[0].line;
	smlm_lent_t lent;

	renew();
	for (uint32_t i = 0; i < COUNT(told); i++) {
		run_noisy_turn(unit, 0, SMLM_PULSE_TIMES);
		smlm_bus_reset(line, SMLM_KINDS_END_Pulse_line_finish);
		SMLM_CHECK(unit,
		    smlm_pulse_calls[SMLM_KINDS_OPERATION_Pulse_line_exchange](
		    line, 10, 2, 0) == 0);
		play(UINT32_MAX);
		report(told[i]);
		SMLM_CHECK(unit, answer->open(line, 0, 0, 0, &lent) ==
		    SMLM_KINDS_ERROR_Pulse_line_answer_Lost);
		SMLM_CHECK(unit, answer->open(line, 0, 0, 0, &lent) ==
		    SMLM_KINDS_ERROR_Pulse_line_answer_Empty);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_driver),
	SMLM_UNIT_CASE(test_fake),
	SMLM_UNIT_CASE(test_nothing_copied),
	SMLM_UNIT_CASE(test_report_beyond_asked),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
