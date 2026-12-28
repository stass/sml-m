/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The cases of every driver of a Pulse.line, over the driver of every port and the
 * RP2040's recorder, whose program the model of its block executes.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pulse.h"
#include "pulse_cases.h"
#include "recorder.h"
#include "recorder_model.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "unit.h"

enum {
	US = 1000,			/* nanoseconds */
	QUEUE = 4,			/* entries that wait for the channel */
	PAUSE_US = 5,
	CARRY_NS = 800,
	/* What the marks behind the turn's time, and the last instructions, take. */
	END_US = SMLM_PULSE_TIMES + SMLM_PULSE_SLACK,
	GUARD = 16,
	GUARD_BYTE = 0xa5
};
/* A handler that is kept from running until the test lets it. */
#define	NOT_YET	((uint64_t)1 << 62)

static const uint32_t pads[PULSE_LINES] = { 9, 4 };
static const uint32_t triggers[PULSE_LINES] = { 2, 7 };

static smlm_pulse_wire_t wire;
static smlm_ready_t ready[PULSE_LINES];

/* The turn that the recorder has. */
static struct {
	const smlm_pulse_line_t	*line;	/* or null */
	uint64_t		 began;	/* in microseconds of the test */
	uint64_t		 ended;	/* in nanoseconds of the turn, or 0 */
	bool			 rose;	/* the wire was told so of the trigger */
	bool			 fell;
	uint32_t		 lasted;	/* the last turn, in microseconds */
	uint32_t		 reports;
} work;

/* What no recorder may do ends the test. */
static void
must(bool holds, const char *what)
{
	if (holds)
		return;
	printf("the recorder: %s\n", what);
	exit(EXIT_FAILURE);
}

/* ------------------------------------------------------- the driver's recorder */

static void
attach(smlm_pulse_line_t *line)
{
	const uint32_t pad = line->client.part;

	smlm_rp2_recorder_configure((smlm_rp2_line_t){ .heard = pad,
	    .played = line->trigger });
	if (recorder_model_rests(pad, false))
		smlm_pulse_wire_let_go(&wire, pad);
	if (recorder_model_rests(line->trigger, true))
		smlm_pulse_wire_trigger(&wire, line->trigger, false, work.began);
}

static void
start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	const smlm_pulse_line_t *const line = (const smlm_pulse_line_t *)client;
	const smlm_rp2_turn_t turn = {
		.line = { .heard = client->part, .played = line->trigger },
		.pulse_us = smlm_pulse_length(client),
		.count = smlm_pulse_asked(client),
		.times = (uint16_t *)(void *)client->bytes };

	(void)unit;
	must(work.line == NULL, "two turns at one time");
	work.line = line;
	work.ended = 0;
	work.rose = work.fell = false;
	recorder_model.handler_ns = NOT_YET;
	smlm_rp2_recorder_start(&turn);
}

/* No handler runs but where the test lets time pass. */
static uint32_t
lock(smlm_bus_t *unit)
{
	(void)unit;
	return (0);
}

static void
unlock(smlm_bus_t *unit, uint32_t before)
{
	(void)unit;
	(void)before;
}

static const smlm_bus_driver_t driver = { .start = start,
	.abort = smlm_pulse_no_abort, .alarm = smlm_pulse_no_alarm,
	.lock = lock, .unlock = unlock };
static smlm_bus_t unit_of_lines;
static const smlm_device_t recorders = SMLM_PULSE_ENTRY(0, "PULSES",
    &unit_of_lines, attach, PULSE_LINES, ready);

/* Tells the wire what the block has done to the trigger since the last time. */
static void
tell_wire(void)
{
	const uint32_t trigger = work.line->trigger;
	const recorder_pad_t *const seen = &recorder_model.pads[trigger];

	must(seen->pulses <= 1, "two pulses in a turn");
	if (seen->pulses == 1 && !work.rose) {
		work.rose = true;
		smlm_pulse_wire_trigger(&wire, trigger, true,
		    work.began + seen->from / US);
	}
	if (work.rose && !work.fell && seen->to > seen->from) {
		work.fell = true;
		smlm_pulse_wire_trigger(&wire, trigger, false,
		    work.began + seen->to / US);
	}
}

void
smlm_rp2_recorder_irq(void)
{
	const uint32_t pad = work.line->client.part, trigger = work.line->trigger;
	const uint64_t now = recorder_model.now;
	smlm_rp2_reply_t reply;

	/* Each end's interrupt stays pending, and comes again in the turn behind it. */
	if (!smlm_rp2_recorder_end(&reply))
		return;
	must(work.ended != 0, "an end in the middle of a turn");
	tell_wire();
	must(recorder_model_settled() && recorder_model_rests(pad, false) &&
	    recorder_model_rests(trigger, true), "at work behind the end");
	work.lasted = (uint32_t)(work.ended / US);
	work.began += now / US + 1;
	work.line = NULL;
	work.reports++;
	/* The next line's turn may start in here. */
	smlm_pulse_report(&unit_of_lines, reply.lost ? SMLM_PULSE_LOST : reply.count);
}

/* ------------------------------------------------------------ what the cases play */

/* How often the part at the line has changed it by then, a high start among them. */
static uint32_t
changes_by(const smlm_pulse_play_t *play, uint64_t ns)
{
	uint32_t count = 0;

	while (count < play->count && (uint64_t)play->at[count] * US <= ns)
		count++;
	return (count + (play->high ? 1 : 0));
}

static bool
part_pulls(uint32_t pad, uint64_t ns)
{
	const uint32_t line = smlm_pulse_wire_line(&wire, pad);

	return (line < PULSE_LINES &&
	    changes_by(&wire.plays[line], ns) % 2 == 0);
}

static bool
at_work(void)
{
	return (work.line != NULL);
}

/* A cycle of the block's. */
static void
pass(void)
{
	recorder_model_pass(1);
	if (work.line == NULL)
		return;
	tell_wire();
	if (work.ended == 0 && recorder_block_ended())
		work.ended = recorder_model.now;
}

static void
play(uint32_t until)
{
	while (recorder_model.now < (uint64_t)until * US && work.ended == 0)
		pass();
}

/* The turn goes on to its end, at most so late behind its time, and is reported. */
static void
end_within(uint32_t us)
{
	const uint32_t reports = work.reports;

	play(2 * SMLM_PULSE_TURN);
	must(work.ended != 0 &&
	    work.ended <= (uint64_t)(SMLM_PULSE_TURN + us) * US, "a late end");
	recorder_model.handler_ns = 0;
	while (work.reports == reports)
		pass();
}

/*
 * What a turn lasts behind its time is the work of the recorder's end, which is held to
 * its own bound and is no part of what the case is told.
 */
static uint32_t
finish(void)
{
	end_within(END_US);
	return (work.lasted < SMLM_PULSE_TURN ? work.lasted : SMLM_PULSE_TURN);
}

/*
 * The channel moves nothing until the listener has stood still for a few microseconds,
 * by which the turn ends later.  It does so before the turn's end where more entries are
 * to come than the queue and the channel hold.
 */
static bool
lose(void)
{
	const smlm_pulse_play_t *const at =
	    &wire.plays[smlm_pulse_wire_line(&wire, work.line->client.part)];
	const uint32_t had = changes_by(at, recorder_model.now),
	    asked = smlm_pulse_asked(&work.line->client);

	if (work.ended != 0 || recorder_model.now >= (uint64_t)SMLM_PULSE_TURN * US ||
	    asked < had + QUEUE + 2)
		return (false);
	recorder_model.pause_from = recorder_model.now;
	recorder_model.pause_to = UINT64_MAX;
	while (!recorder_block_stood_still())
		pass();
	recorder_model.pause_to = recorder_model.now + PAUSE_US * US;
	end_within(END_US + PAUSE_US + SMLM_PULSE_SLACK);
	recorder_model.pause_from = recorder_model.pause_to = 0;
	return (true);
}

/* ---------------------------------------------------------------------- the test */

static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t before[GUARD];
	alignas(SMLM_ARENA_ALIGN) smlm_pulse_line_t line;
	uint8_t behind[GUARD];
} places[PULSE_LINES];

static void
renew(void)
{
	memset(&work, 0, sizeof(work));
	memset(ready, 0, sizeof(ready));
	recorder_model_reset();
	recorder_model.part_pulls = part_pulls;
	recorder_model.stays_pending = true;
	/* So that the last entry is on its way when the handler comes. */
	recorder_model.carry_ns = CARRY_NS;
	unit_of_lines = (smlm_bus_t)SMLM_PULSE_UNIT(&driver);
	wire = (smlm_pulse_wire_t){ .ready = ready };
	memcpy(wire.pads, pads, sizeof(pads));
	memcpy(wire.triggers, triggers, sizeof(triggers));
	memset(places, GUARD_BYTE, sizeof(places));
	for (uint32_t i = 0; i < PULSE_LINES; i++) {
		const int64_t values[SMLM_KINDS_PARAMETERS_Pulse_line] = {
			[SMLM_KINDS_PARAMETER_Pulse_line_line] = pads[i],
			[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = triggers[i],
		};

		memset(&places[i].line, 0, sizeof(places[i].line));
		recorders.configure(recorders.state, &ready[i], &places[i].line,
		    values, NULL, SMLM_KINDS_END_Pulse_line_finish);
	}
}

static bool
guards_stand(void)
{
	for (uint32_t i = 0; i < PULSE_LINES; i++) {
		if (places[i].line.trigger != triggers[i])
			return (false);
		for (uint32_t at = 0; at < GUARD; at++)
			if (places[i].before[at] != GUARD_BYTE ||
			    places[i].behind[at] != GUARD_BYTE)
				return (false);
	}
	return (true);
}

static void
test_cases(smlm_unit_t *unit)
{
	const smlm_pulse_t under_test = { .device = &recorders,
	    .lines = { &places[0].line, &places[1].line }, .wire = &wire,
	    .renew = renew, .at_work = at_work, .play = play, .finish = finish,
	    .lose = lose };

	for (uint32_t i = 0; i < SMLM_PULSE_CASES; i++) {
		const smlm_pulse_case_t *const c = &smlm_pulse_cases[i];

		/* A seed is that of the random case, the last. */
		for (uint32_t seed = 1; seed <= (i == SMLM_PULSE_CASES - 1 ? 3 : 1);
		    seed++) {
			const uint32_t line = c->run(&under_test, seed);

			if (line != 0) {
				smlm_unit_fail(unit, "pulse_cases.c", (int)line,
				    c->name);
				printf("the wire: %s\n",
				    smlm_pulse_breach_name(wire.breach));
			}
			SMLM_CHECK_EQ(unit, line, 0);
			SMLM_CHECK(unit, guards_stand());
		}
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_cases),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, 1, argc, argv));
}
