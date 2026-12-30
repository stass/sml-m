/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The looks at pads that change, over a model of a port.  Each case runs on a chip that
 * interrupts at a level and on one that latches an edge, where the two can differ.
 */

#include <stdbool.h>
#include <stdint.h>

#include "looks.h"
#include "looks_model.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	APART = SMLM_LOOKS_APART_US,
	REST = SMLM_LOOKS_REST_US,
	SECOND = 1000000,
	/* The bounds of a second, of the timer's looks and of each pad's handler. */
	MOST_LOOKS = SECOND / SMLM_LOOKS_LEAST_US + 1,
	MOST_ENTRIES = SECOND / REST,
	LONG_AGO = 3 * REST,		/* longer than any rest */
	LINE_REST = 12750		/* of a line that has less than the unit */
};

/* ------------------------------------------------------------ the lines */

enum { LINES = SMLM_LOOKS_PADS, EVENTS = 128 };

/* What a line was told: a change, or its rest, which has no levels. */
typedef struct event {
	bool		rest;
	uint32_t	before;
	uint32_t	after;
	uint64_t	stood;
	uint64_t	at;
} event_t;

/* A line with what it was told, the first EVENTS of it in full. */
typedef struct heard {
	smlm_looks_line_t	line;	/* first: a listener is handed it */
	event_t			events[EVENTS];
	uint32_t		count;
	uint32_t		changes;
	uint32_t		rests;
} heard_t;

static looks_model_t model;
static heard_t heard[LINES];

static void
note(smlm_looks_line_t *line, event_t event)
{
	heard_t *h = (heard_t *)line;

	event.at = model.now;
	if (h->count < EVENTS)
		h->events[h->count] = event;
	h->count++;
}

static void
changed(smlm_looks_line_t *line, uint32_t before, uint32_t after,
    uint64_t stood)
{
	((heard_t *)line)->changes++;
	note(line, (event_t){ .before = before, .after = after,
	    .stood = stood });
}

static void
rested(smlm_looks_line_t *line)
{
	((heard_t *)line)->rests++;
	note(line, (event_t){ .rest = true });
}

static const smlm_looks_listener_t listener = { .changed = changed,
	.rested = rested };

/* Listens to pad_count pads from first on, by a line that has heard nothing. */
static heard_t *
listen(uint32_t number, uint32_t first, uint32_t pad_count, uint32_t rest)
{
	heard_t *h = &heard[number];

	*h = (heard_t){ .line = { .told = &listener,
	    .pads = { first, first + 1 }, .pad_count = pad_count,
	    .rest = rest } };
	smlm_looks_add(&model.looks, &h->line);
	return (h);
}

/* A chip with one line of one pad, which has rested. */
static heard_t *
open_one(looks_chip_t chip)
{
	heard_t *h;

	looks_model_open(&model, chip);
	h = listen(0, 0, 1, REST);
	looks_model_run(&model, LONG_AGO);
	return (h);
}

/* ------------------------------------------------------------- the cases */

static void
test_rest_takes_no_time(smlm_unit_t *u)
{
	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	for (uint32_t i = 0; i < LINES; i++)
		listen(i, i, 1, REST);
	looks_model_run(&model, SECOND);
	SMLM_CHECK_EQ(u, model.entries, 0);
	SMLM_CHECK_EQ(u, model.looks_made, 0);
	SMLM_CHECK_EQ(u, model.alarms, 0);
	SMLM_CHECK_EQ(u, model.asked, LINES);
}

/* A knob's two contacts: what is told of each change, and what one change costs. */
static void
test_change_is_told(smlm_unit_t *u)
{
	const event_t *e = heard[0].events;

	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	listen(0, 4, 2, REST);
	listen(1, 6, 1, REST);
	looks_model_run(&model, LONG_AGO);
	looks_model_change(&model, 5);
	looks_model_run(&model, 10 * APART + 1);
	looks_model_change(&model, 4);
	looks_model_run(&model, LONG_AGO);

	SMLM_CHECK_EQ(u, heard[0].count, 4);
	SMLM_CHECK(u, e[0].rest);
	SMLM_CHECK_EQ(u, e[1].before, 3);
	SMLM_CHECK_EQ(u, e[1].after, 1);
	SMLM_CHECK(u, e[1].stood == LONG_AGO);
	SMLM_CHECK_EQ(u, e[2].before, 1);
	SMLM_CHECK_EQ(u, e[2].after, 0);
	SMLM_CHECK(u, e[2].stood == 11 * APART);
	SMLM_CHECK(u, e[3].rest);
	SMLM_CHECK_EQ(u, heard[1].changes, 0);
	SMLM_CHECK_EQ(u, model.entries, 1);
	SMLM_CHECK_EQ(u, model.looks_made, 11 + REST / APART);
	SMLM_CHECK_EQ(u, model.unlocked, 0);
}

/*
 * A pad changes for good before each call that the port gets, from the last look to the
 * end of the asking, and a while behind it.  The change is told within one distance.
 */
static void
test_change_at_every_point(smlm_unit_t *u)
{
	for (looks_chip_t chip = 0; chip < LOOKS_CHIPS; chip++) {
		for (uint32_t before = 1; before <= 7; before++) {
			uint32_t calls;

			looks_model_open(&model, chip);
			listen(0, 0, 1, REST);
			listen(1, 1, 2, REST);
			looks_model_change(&model, 1);
			looks_model_run(&model, REST - 1);
			calls = model.calls;
			model.change_at = calls + before;
			looks_model_run(&model, APART + 2);
			/* Three pads are looked at, and then asked for. */
			SMLM_CHECK(u, model.looks.looking == (before <= 6));
			if (before > 6) {
				model.change_at = 0;
				looks_model_change(&model, 0);
			}
			looks_model_run(&model, APART);
			SMLM_CHECK_EQ(u, heard[0].changes, 1);
			SMLM_CHECK_EQ(u, model.pads[0].high, false);
		}
	}
}

/*
 * Pulses that are over when their handler runs and that no look meets, since seven
 * looks are as far apart as two pulses: 985 in a second.  The handler's entries are
 * counted, as nothing is ever told.
 */
static void
test_pulse_that_is_gone(smlm_unit_t *u)
{
	enum { LATE = 20, PULSE = LATE / 2 };
	static const uint32_t pulses[] = { 7 * (APART + LATE) - PULSE,
	    PULSE };

	for (looks_chip_t chip = 0; chip < LOOKS_CHIPS; chip++) {
		const heard_t *h = open_one(chip);

		model.late = LATE;
		looks_model_wire(&model, 0, pulses, COUNT(pulses), true);
		looks_model_run(&model, SECOND);
		SMLM_CHECK_EQ(u, h->changes, 0);
		SMLM_CHECK(u, model.entries > MOST_ENTRIES / 2);
		SMLM_CHECK(u, model.entries <= MOST_ENTRIES);
		SMLM_CHECK(u, model.looks_made <= MOST_LOOKS);
	}
}

/* Twelve wires that each reading finds changed, and handlers later than the pace. */
static void
test_wires_that_always_change(smlm_unit_t *u)
{
	for (uint32_t late = 0; late <= 2 * APART; late += APART) {
		looks_model_open(&model, LOOKS_CHIP_LEVEL);
		for (uint32_t i = 0; i < LINES; i++)
			listen(i, i, 1, REST);
		model.late = late;
		model.late_varies = true;
		model.restless = true;
		looks_model_change(&model, 0);
		looks_model_run(&model, SECOND);
		SMLM_CHECK_EQ(u, model.entries, 1);
		SMLM_CHECK(u, model.looks_made <= MOST_LOOKS);
		SMLM_CHECK(u, model.nearest >= APART);
		for (uint32_t i = 0; i < LINES; i++)
			SMLM_CHECK(u, heard[i].changes >= model.looks_made);
	}
}

/*
 * The stretches of a remote control's code at a receiver's tolerance, with a handler
 * that is up to 150 us late: none is missed, each is right to one distance between
 * looks, and so is the whole.
 */
static void
test_times_are_the_clocks(smlm_unit_t *u)
{
	enum { LATE = 150, WRONG = APART + LATE };
	static const uint32_t code[] = { LONG_AGO, 9000, 4500, 560, 560, 280,
	    1690, 690, 430, 560, 1690, 560, 560, 280, 280, 690, 1560, 560 };

	for (uint32_t series = 0; series < 50; series++) {
		heard_t *h = open_one(LOOKS_CHIP_LEVEL);
		int64_t whole = 0;

		h->count = 0;
		h->changes = 0;
		model.series = series;
		model.late = LATE;
		model.late_varies = true;
		looks_model_wire(&model, 0, code, COUNT(code), false);
		looks_model_run(&model, (uint64_t)5 * LONG_AGO);
		SMLM_CHECK_EQ(u, h->changes, COUNT(code));
		/* The rest and the change that ends it, then the code's stretches. */
		for (uint32_t i = 1; i < COUNT(code); i++) {
			const int64_t wrong = (int64_t)h->events[i + 1].stood -
			    code[i];

			SMLM_CHECK(u, !h->events[i + 1].rest);
			SMLM_CHECK(u, wrong >= -WRONG && wrong <= WRONG);
			whole += wrong;
		}
		SMLM_CHECK(u, whole >= -WRONG && whole <= WRONG);
	}
}

/* One line moves and one rests, whose rests are their own. */
static void
test_rest_is_the_lines_own(smlm_unit_t *u)
{
	static const uint32_t wire[] = { 1000 };

	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	listen(0, 0, 1, REST);
	listen(1, 1, 1, LINE_REST);
	looks_model_wire(&model, 0, wire, COUNT(wire), true);
	looks_model_run(&model, 5000);
	looks_model_change(&model, 1);
	looks_model_run(&model, SECOND);

	SMLM_CHECK_EQ(u, heard[0].rests, 0);
	SMLM_CHECK_EQ(u, heard[1].count, 2);
	SMLM_CHECK_EQ(u, heard[1].changes, 1);
	SMLM_CHECK(u, heard[1].events[1].rest);
	SMLM_CHECK(u, heard[1].events[1].at - heard[1].events[0].at >=
	    LINE_REST);
	SMLM_CHECK(u, heard[1].events[1].at - heard[1].events[0].at <
	    LINE_REST + APART);
	SMLM_CHECK_EQ(u, model.entries, 1);
}

/* A late look finds a rest over and the pad changed. */
static void
test_rest_is_told_before_the_change(smlm_unit_t *u)
{
	const event_t *e = heard[0].events;

	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	listen(0, 0, 1, LINE_REST);
	looks_model_change(&model, 0);
	looks_model_run(&model, LINE_REST - APART);
	model.late = 2 * APART;
	looks_model_run(&model, APART + 1);
	looks_model_change(&model, 0);
	looks_model_run(&model, 3 * APART);

	SMLM_CHECK_EQ(u, heard[0].count, 3);
	SMLM_CHECK(u, !e[0].rest);
	SMLM_CHECK(u, e[1].rest);
	SMLM_CHECK(u, !e[2].rest);
	SMLM_CHECK(u, e[1].at == e[2].at);
	SMLM_CHECK(u, e[2].stood >= LINE_REST);
}

/*
 * A line goes while another moves.  Its next holder begins at the levels as they are,
 * and has not rested until its own time has passed.
 */
static void
test_holder_goes_and_another_comes(smlm_unit_t *u)
{
	static const uint32_t wire[] = { 1000 };
	heard_t *next;
	uint32_t count;

	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	listen(0, 0, 1, REST);
	listen(1, 1, 1, REST);
	looks_model_wire(&model, 0, wire, COUNT(wire), true);
	looks_model_run(&model, LONG_AGO);
	smlm_looks_remove(&model.looks, &heard[1].line);
	count = heard[1].count;
	looks_model_change(&model, 1);
	looks_model_run(&model, LONG_AGO);
	SMLM_CHECK_EQ(u, heard[1].count, count);
	SMLM_CHECK(u, heard[0].changes > 2 * LONG_AGO / wire[0] - 2);
	SMLM_CHECK_EQ(u, model.entries, 1);
	smlm_looks_remove(&model.looks, &heard[1].line);

	next = listen(1, 1, 1, REST);
	looks_model_run(&model, REST / 2);
	looks_model_change(&model, 1);
	looks_model_run(&model, APART);
	SMLM_CHECK_EQ(u, next->count, 1);
	SMLM_CHECK_EQ(u, next->events[0].before, 0);
	SMLM_CHECK(u, next->events[0].stood <= REST / 2 + APART);

	smlm_looks_remove(&model.looks, &heard[0].line);
	smlm_looks_remove(&model.looks, &next->line);
	SMLM_CHECK(u, looks_model_quiet(&model));
}

/*
 * A line goes while every pad rests, whose wire then costs nothing.  The same line comes
 * back and has a rest anew.
 */
static void
test_line_goes_at_rest(smlm_unit_t *u)
{
	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	listen(0, 0, 1, REST);
	listen(1, 1, 1, REST);
	looks_model_change(&model, 0);
	looks_model_run(&model, LONG_AGO);
	SMLM_CHECK_EQ(u, heard[0].rests, 1);
	smlm_looks_remove(&model.looks, &heard[0].line);
	SMLM_CHECK(u, !model.pads[0].asked);
	looks_model_change(&model, 0);
	looks_model_run(&model, LONG_AGO);
	SMLM_CHECK_EQ(u, model.entries, 1);

	smlm_looks_add(&model.looks, &heard[0].line);
	looks_model_run(&model, LONG_AGO);
	looks_model_change(&model, 0);
	looks_model_run(&model, APART);
	SMLM_CHECK_EQ(u, heard[0].rests, 2);
	SMLM_CHECK_EQ(u, heard[0].changes, 2);
}

/* Every pad changes at once: one report begins the looks, and the rest find them. */
static void
test_reports_at_once(smlm_unit_t *u)
{
	uint32_t calls;

	looks_model_open(&model, LOOKS_CHIP_LEVEL);
	for (uint32_t i = 0; i < LINES; i++)
		listen(i, i, 1, REST);
	calls = model.calls;
	for (uint32_t i = 0; i < LINES; i++)
		looks_model_change(&model, i);
	looks_model_run(&model, APART);
	SMLM_CHECK_EQ(u, model.entries, LINES);
	/* Each pad was forgotten once and read once. */
	SMLM_CHECK_EQ(u, model.calls - calls, 2 * LINES);
}

/* A pad that changes while its line is added is told of, and no pad stays asked. */
static void
test_change_while_a_line_is_added(smlm_unit_t *u)
{
	for (looks_chip_t chip = 0; chip < LOOKS_CHIPS; chip++) {
		looks_model_open(&model, chip);
		/* Two calls read the pads, and the third asks for the first. */
		model.change_at = 3;
		listen(0, 0, 2, REST);
		looks_model_run(&model, APART);
		SMLM_CHECK_EQ(u, heard[0].changes, 1);
		SMLM_CHECK(u, model.looks.looking);
		SMLM_CHECK(u, !model.pads[0].asked && !model.pads[1].asked);
	}
}

/*
 * The engine is given up with a look and a report of a pad due.  Neither does anything,
 * nor does either disturb the lines of a second engine.
 */
static void
test_stop_with_handlers_due(smlm_unit_t *u)
{
	for (uint32_t looking = 0; looking < 2; looking++) {
		heard_t *h = open_one(LOOKS_CHIP_LEVEL);
		uint32_t count;
		uint32_t calls;

		model.late = 50;
		looks_model_change(&model, 0);
		if (looking != 0)
			looks_model_run(&model, 60);
		count = h->count;
		smlm_looks_stop(&model.looks);
		SMLM_CHECK(u, looks_model_quiet(&model));
		calls = model.calls;
		looks_model_run(&model, 3 * APART);
		looks_model_stale_alarm(&model);
		SMLM_CHECK_EQ(u, model.entries, 1);
		SMLM_CHECK_EQ(u, model.calls, calls);
		SMLM_CHECK(u, looks_model_quiet(&model));
		SMLM_CHECK_EQ(u, h->count, count);

		h = listen(0, 0, 1, REST);
		looks_model_stale_alarm(&model);
		SMLM_CHECK(u, !model.looks.looking);
		looks_model_change(&model, 0);
		looks_model_run(&model, 60);
		SMLM_CHECK(u, model.looks.looking);
		calls = model.calls;
		looks_model_stale_alarm(&model);
		SMLM_CHECK_EQ(u, model.calls, calls);
		looks_model_run(&model, LONG_AGO);
		SMLM_CHECK_EQ(u, h->changes, 1);
		SMLM_CHECK_EQ(u, h->rests, 1);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_rest_takes_no_time),
	SMLM_UNIT_CASE(test_change_is_told),
	SMLM_UNIT_CASE(test_change_at_every_point),
	SMLM_UNIT_CASE(test_pulse_that_is_gone),
	SMLM_UNIT_CASE(test_wires_that_always_change),
	SMLM_UNIT_CASE(test_times_are_the_clocks),
	SMLM_UNIT_CASE(test_rest_is_the_lines_own),
	SMLM_UNIT_CASE(test_rest_is_told_before_the_change),
	SMLM_UNIT_CASE(test_holder_goes_and_another_comes),
	SMLM_UNIT_CASE(test_line_goes_at_rest),
	SMLM_UNIT_CASE(test_reports_at_once),
	SMLM_UNIT_CASE(test_change_while_a_line_is_added),
	SMLM_UNIT_CASE(test_stop_with_handlers_due),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
