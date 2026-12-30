/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What looks at pads cost and how late they come: measure_looks.h. */

#include <stddef.h>

#include "measure_looks.h"

/* A look that comes later than this behind its time is one too late. */
#define	LATE_US		150u
#define	CYCLES		0xffffffu	/* the bits of a count of cycles */
#define	US_A_SECOND	1000000u
#define	MILLIONTHS	1000000u

/*
 * The stretches, in their order.  In the first the thread has the board alone, whose passes
 * are what its processor does; behind it the board begins what it does beside the looks.
 * One that listens is held against the last before it that does not.  The changes are of
 * the first pad.  In one that is not counted the handlers do nothing for the measurement,
 * so that it tells what the unit takes.  The two long ones have a million looks each.  The
 * asking for every pad comes last, since it holds interrupts off for longest, which a radio's
 * controller may answer with an end of the firmware.
 */
typedef struct stretch {
	const char			*name;
	uint32_t			 change_us;
	bool				 alone;
	bool				 listens;
	bool				 counted;
	bool				 all_change;	/* every pad, at every look */
	smlm_measure_looks_stretch_t	 board;
} stretch_t;

enum { MILLION = 130 };		/* seconds, at 125 us from look to look */

/* Behind every stretch, while each pass still asks whether it has come. */
#define	NO_CHANGE_US	4000000000u

static const stretch_t stretches[] = {
	{ .name = "== the board alone", .change_us = 10000, .alone = true,
	    .board.seconds = 10 },
	{ .name = "== nothing listens", .change_us = 10000, .board.seconds = 20 },
	{ .name = "== at rest", .change_us = NO_CHANGE_US, .listens = true,
	    .counted = true, .board.seconds = 10 },
	{ .name = "== one pad changes, not counted", .change_us = 10000, .listens = true,
	    .board.seconds = 20 },
	{ .name = "== one pad changes", .change_us = 10000, .listens = true,
	    .counted = true, .board.seconds = MILLION },
	{ .name = "== every pad changes at each look, not counted", .change_us = 10000,
	    .listens = true, .all_change = true, .board.seconds = 20 },
	{ .name = "== every pad changes at each look", .change_us = 10000,
	    .listens = true, .counted = true, .all_change = true,
	    .board.seconds = MILLION },
	{ .name = "== nothing listens, again", .change_us = 10000, .board.seconds = 20 },
	{ .name = "== nothing listens, a busy console", .change_us = 10000,
	    .board = { .seconds = 10, .busy = true } },
	{ .name = "== every pad changes, a busy console, not counted", .change_us = 10000,
	    .listens = true, .all_change = true,
	    .board = { .seconds = 10, .busy = true } },
	{ .name = "== every pad changes, a busy console", .change_us = 10000,
	    .listens = true, .counted = true, .all_change = true,
	    .board = { .seconds = 10, .busy = true } },
	{ .name = "== nothing listens, probed", .change_us = 10000,
	    .board = { .seconds = 20, .probed = true } },
	{ .name = "== every pad changes, probed", .change_us = 10000, .listens = true,
	    .all_change = true, .board = { .seconds = 20, .probed = true } },
	{ .name = "== nothing listens, at the end", .change_us = 10000,
	    .board.seconds = 20 },
	{ .name = "== a change behind each rest, not counted", .change_us = 21500,
	    .listens = true, .board.seconds = 20 },
	{ .name = "== a change behind each rest", .change_us = 21500, .listens = true,
	    .counted = true, .board.seconds = 30 },
};

/* A handler's visits of one kind. */
typedef struct visits {
	uint32_t	count;
	uint32_t	longest;	/* cycles, as the sum */
	uint64_t	cycles;
} visits_t;

/*
 * What the handlers count, in one stretch.  The thread clears it before a line is there
 * and reads it when none is there any more.
 */
static struct figures {
	visits_t	looks;		/* that set the timer again */
	visits_t	ends;		/* that found a rest and asked for every pad */
	visits_t	reports;
	visits_t	holds;		/* of the unit's lock */
	uint32_t	timed;		/* the looks that the next three are of */
	uint64_t	late;		/* ticks, the sum */
	uint32_t	latest;
	uint32_t	too_late;
	uint32_t	apart;		/* cycles, the most from look to look */
	uint32_t	last;		/* the beginning of the last look, if it is known */
	bool		last_known;
	uint32_t	changes;
	uint32_t	rests;
} figures;

static bool	counted;
static bool	all_change;
static bool	turned_over;
static uint32_t	most_late;		/* ticks: LATE_US, cut to whole ones */
static uint32_t	held_since;
static uint32_t	depth;			/* of the lock, which a report takes again */

/* ---------------------------------------------------------------------- the lines */

static void
changed(smlm_looks_line_t *line, uint32_t before, uint32_t after, uint64_t stood)
{
	(void)line;
	(void)before;
	(void)after;
	(void)stood;
	figures.changes++;
}

static void
rested(smlm_looks_line_t *line)
{
	(void)line;
	figures.rests++;
}

static const smlm_looks_listener_t counting = { .changed = changed, .rested = rested };
static smlm_looks_line_t lines[SMLM_LOOKS_PADS];

static void
listen(void)
{
	for (uint32_t i = 0; i < SMLM_LOOKS_PADS; i++) {
		lines[i] = (smlm_looks_line_t){ .told = &counting,
		    .pads = { smlm_measure_looks_pads[i] }, .pad_count = 1,
		    .rest = smlm_measure_looks_unit.rest };
		smlm_looks_add(&smlm_measure_looks_unit, &lines[i]);
	}
}

/* ------------------------------------------------------------------- the handlers */

static uint32_t
ticks(uint32_t us)
{
	return ((uint32_t)((uint64_t)us * smlm_measure_looks_tick_hz / US_A_SECOND));
}

static void
visited(visits_t *visits, uint32_t cycles)
{
	cycles &= CYCLES;
	visits->count++;
	visits->cycles += cycles;
	if (cycles > visits->longest)
		visits->longest = cycles;
}

bool
smlm_measure_looks_level(bool high)
{
	return (high != turned_over);
}

/*
 * A handler that is early, or behind the last look, is a visit but no look.  What is done
 * here for the measurement comes before the beginning that is answered.
 */
uint32_t
smlm_measure_looks_timer_begins(void)
{
	const smlm_looks_t *const unit = &smlm_measure_looks_unit;
	const uint32_t entered = smlm_measure_looks_cycles();
	uint64_t now;
	uint32_t late, apart;

	if (all_change)
		turned_over = !turned_over;
	if (!counted)
		return (entered);
	now = unit->port->clock(&smlm_measure_looks_unit);
	if (!unit->looking || now < unit->due)
		return (smlm_measure_looks_cycles());
	late = (uint32_t)(now - unit->due);
	figures.timed++;
	figures.late += late;
	if (late > figures.latest)
		figures.latest = late;
	if (late > most_late)
		figures.too_late++;
	apart = (entered - figures.last) & CYCLES;
	if (figures.last_known && apart > figures.apart)
		figures.apart = apart;
	figures.last = entered;
	figures.last_known = true;
	return (smlm_measure_looks_cycles());
}

void
smlm_measure_looks_timer_ends(uint32_t began)
{
	const uint32_t ended = smlm_measure_looks_cycles();

	if (counted)
		visited(smlm_measure_looks_unit.looking ? &figures.looks : &figures.ends,
		    ended - began);
}

/*
 * The look that a report makes is the one before the first of the timer, whose handler may
 * interrupt this one's end.
 */
uint32_t
smlm_measure_looks_report_begins(void)
{
	if (counted && !smlm_measure_looks_unit.looking) {
		figures.last = smlm_measure_looks_cycles();
		figures.last_known = true;
	}
	return (smlm_measure_looks_cycles());
}

void
smlm_measure_looks_report_ends(uint32_t began)
{
	const uint32_t ended = smlm_measure_looks_cycles();

	if (counted)
		visited(&figures.reports, ended - began);
}

void
smlm_measure_looks_locked(void)
{
	if (counted && depth++ == 0)
		held_since = smlm_measure_looks_cycles();
}

void
smlm_measure_looks_unlocks(void)
{
	const uint32_t ended = smlm_measure_looks_cycles();

	if (counted && --depth == 0)
		visited(&figures.holds, ended - held_since);
}

/* --------------------------------------------------------------------- the thread */

/* Works for the stretch's time.  Answers the passes. */
[[gnu::noinline]] static uint32_t
work(const stretch_t *stretch)
{
	smlm_looks_t *const unit = &smlm_measure_looks_unit;
	uint64_t changed_at = unit->port->clock(unit);
	const uint64_t until = changed_at +
	    (uint64_t)stretch->board.seconds * smlm_measure_looks_tick_hz;
	const uint32_t change = ticks(stretch->change_us);
	uint64_t now;
	uint32_t passes = 0;
	bool up = false;

	while ((now = unit->port->clock(unit)) < until) {
		if (now - changed_at >= change) {
			changed_at = now;
			up = !up;
			smlm_measure_looks_pull(up);
		}
		smlm_measure_looks_beside(&stretch->board, now);
		passes++;
	}
	return (passes);
}

static void
say_visits(const char *what, const visits_t *visits)
{
	smlm_measure_looks_say(what);
	smlm_measure_looks_say_value("  how many", visits->count);
	if (visits->count == 0)
		return;
	smlm_measure_looks_say_value("  cycles, mean",
	    (uint32_t)(visits->cycles / visits->count));
	smlm_measure_looks_say_value("  cycles, longest", visits->longest);
}

static void
say_figures(void)
{
	say_visits("looks", &figures.looks);
	say_visits("looks that ask for every pad", &figures.ends);
	say_visits("reports of a pad", &figures.reports);
	say_visits("holds of the lock", &figures.holds);
	smlm_measure_looks_say_value("changes told", figures.changes);
	smlm_measure_looks_say_value("rests told", figures.rests);
	if (figures.timed == 0)
		return;
	smlm_measure_looks_say_value("late, thousandths of a tick, mean",
	    (uint32_t)(figures.late * 1000 / figures.timed));
	smlm_measure_looks_say_value("late, ticks, most", figures.latest);
	smlm_measure_looks_say_value("looks too late", figures.too_late);
	smlm_measure_looks_say_value("cycles from look to look, most", figures.apart);
}

/* A share of what the processor does, by passes a second, thousandfold. */
static uint32_t
share(uint64_t passes, uint64_t all)
{
	return ((uint32_t)(passes * MILLIONTHS / all));
}

/* Answers false where looks were to come and none did. */
static bool
measure(const stretch_t *stretch)
{
	static uint64_t alone, beside;	/* passes a second, thousandfold */
	uint64_t speed;

	figures = (struct figures){ 0 };
	smlm_measure_looks_stretch_begins(&stretch->board);
	all_change = stretch->all_change;
	counted = stretch->counted;
	if (stretch->listens)
		listen();
	speed = (uint64_t)work(stretch) * 1000 / stretch->board.seconds;
	/* The lock is told of its end as it was of its beginning: both or neither. */
	smlm_looks_stop(&smlm_measure_looks_unit);
	counted = false;
	all_change = false;
	turned_over = false;
	smlm_measure_looks_stretch_ends(&stretch->board);

	smlm_measure_looks_say(stretch->name);
	smlm_measure_looks_say_value("passes a second", (uint32_t)(speed / 1000));
	if (stretch->alone) {
		alone = beside = speed;
		return (true);
	}
	if (stretch->counted)
		say_figures();
	if (!stretch->listens) {
		beside = speed;
		smlm_measure_looks_say_value("millionths of the processor left",
		    share(speed, alone));
	} else if (speed <= beside) {
		smlm_measure_looks_say_value(stretch->counted ?
		    "millionths of the processor taken, with the counting" :
		    "millionths of the processor taken",
		    share(beside - speed, alone));
	} else {
		smlm_measure_looks_say_value("millionths of the processor gained",
		    share(speed - beside, alone));
	}
	smlm_measure_looks_stretch_says(&stretch->board);
	if (!stretch->counted || stretch->change_us == NO_CHANGE_US || figures.timed > 0)
		return (true);
	smlm_measure_looks_say("no look came: the first pad does not change");
	return (false);
}

bool
smlm_measure_looks_run(void)
{
	static bool begun;	/* what the board does beside the looks */

	bool looked = true;

	most_late = ticks(LATE_US);
	smlm_measure_looks_say_value("ticks late that a look may be", most_late);
	smlm_measure_looks_say_value("ticks from look to look", smlm_measure_looks_unit.apart);
	smlm_measure_looks_say_value("ticks a second", smlm_measure_looks_tick_hz);
	for (size_t i = 0; i < sizeof(stretches) / sizeof(stretches[0]); i++) {
		if ((stretches[i].alone && begun) ||
		    (stretches[i].board.busy && !smlm_measure_looks_writes))
			continue;
		looked = measure(&stretches[i]) && looked;
		if (stretches[i].alone) {
			smlm_measure_looks_beside_begins();
			begun = true;
		}
	}
	return (looked);
}
