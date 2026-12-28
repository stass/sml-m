/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The cases of the driver of timed pulses: pulse_cases.h. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pulse_cases.h"
#include "smlm_kind_Pulse_line.h"

enum {
	ANSWER = SMLM_KINDS_OPERATION_Pulse_line_answer,
	EXCHANGE = SMLM_KINDS_OPERATION_Pulse_line_exchange,
	EMPTY = SMLM_KINDS_ERROR_Pulse_line_answer_Empty,
	LOST = SMLM_KINDS_ERROR_Pulse_line_answer_Lost,
	BUSY = SMLM_KINDS_ERROR_Pulse_line_exchange_Busy,
	RANGE = SMLM_KINDS_ERROR_Pulse_line_exchange_Range,
	FINISH = SMLM_KINDS_END_Pulse_line_finish,
};

/*
 * What the kind promises a program, in microseconds but for the times: stated here a
 * second time, so that a driver with another figure fails.
 */
enum { TURN = 65535, SLACK = 4, LONGEST = 65531, TIMES = 84 };

/* The line of a case that has one, and the other of its recorder. */
enum { LINE, OTHER };

/* How many turns a random run has. */
enum { TURNS = 2000 };

/* Ends the case, which failed, unless the condition holds. */
#define	REQUIRE(condition) do {						\
	if (!(condition))						\
		return ((uint32_t)__LINE__);				\
} while (0)

/* Ends the case where a part of it failed. */
#define	PASS(part) do {							\
	const uint32_t failed_at = (part);				\
									\
	if (failed_at != 0)						\
		return (failed_at);					\
} while (0)

/* --------------------------------------------------- the recorder at hand */

/* One exchange, and what the part does in its turn. */
typedef struct {
	uint32_t		pulse;
	uint32_t		count;
	smlm_pulse_play_t	play;
} exchange_t;

/* A sonar's answer, and another at the other line. */
static const exchange_t near_wall = { 10, 2,
    { .count = 2, .at = { 460, 1620 } } };
static const exchange_t far_wall = { 12, 2,
    { .count = 2, .at = { 505, 20317 } } };

/*
 * The reply that the kind promises for the exchange that the line has: every stretch at
 * its pad that ended within the turn, the first a low one, and at most as many as were
 * asked for.
 */
static uint32_t
reply_of(const smlm_pulse_t *b, uint32_t line, const exchange_t *x,
    uint32_t times[TIMES])
{
	const smlm_pulse_play_t seen =
	    smlm_pulse_wire_seen(b->wire, line, x->pulse, &x->play);
	uint32_t kept = 0, last = 0;

	if (seen.high && kept < x->count)
		times[kept++] = 0;
	for (uint32_t i = 0; i < seen.count && seen.at[i] <= TURN &&
	    kept < x->count; i++) {
		times[kept++] = seen.at[i] - last;
		last = seen.at[i];
	}
	return (kept);
}

/* Whether the driver signaled the line since this was asked last. */
static bool
signaled(const smlm_pulse_t *b, uint32_t line)
{
	const bool is = b->device->ready[line].signaled != 0;

	b->device->ready[line].signaled = 0;
	return (is);
}

static void
reset(const smlm_pulse_t *b, uint32_t line)
{
	b->device->reset(b->lines[line], FINISH);
}

static uint32_t
exchange(const smlm_pulse_t *b, uint32_t line, uint32_t pulse, uint32_t count)
{
	return ((uint32_t)b->device->calls[EXCHANGE](b->lines[line], pulse,
	    count, 0));
}

static uint32_t
open_answer(const smlm_pulse_t *b, uint32_t line, smlm_lent_t *lent)
{
	return ((uint32_t)b->device->scopes[ANSWER].open(b->lines[line], 0, 0,
	    0, lent));
}

static uint32_t
nothing_to_take(const smlm_pulse_t *b, uint32_t line)
{
	smlm_lent_t lent;

	REQUIRE(open_answer(b, line, &lent) == EMPTY);
	return (0);
}

/* A line with nothing to take that can start nothing yet either. */
static uint32_t
waits(const smlm_pulse_t *b, uint32_t line)
{
	REQUIRE(exchange(b, line, 1, 1) == BUSY);
	PASS(nothing_to_take(b, line));
	return (0);
}

/* The exchange is accepted, and the pulses at the line are counted from here on. */
static uint32_t
starts(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	b->wire->plays[line] = x->play;
	b->wire->pulses[line] = 0;
	REQUIRE(exchange(b, line, x->pulse, x->count) == 0);
	return (0);
}

/* The exchange's one pulse was played at its line, and whole. */
static uint32_t
played_whole(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	const smlm_pulse_wire_t *wire = b->wire;

	REQUIRE(wire->breach == PULSE_WIRE_HOLDS);
	REQUIRE(wire->pulses[line] == (x->pulse > 0 ? 1 : 0));
	if (x->pulse > 0)
		REQUIRE(wire->length[line] >= x->pulse &&
		    wire->length[line] <= x->pulse + SLACK);
	return (0);
}

/*
 * The turn of the line runs to its end: its pulse whole, until its reply is whole too
 * and no longer, and to the last of a turn's time where times are missing or the recorder
 * cannot tell that none is.
 */
static uint32_t
finishes(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	uint32_t times[TIMES], lasted, recorded = 0;
	const uint32_t count = reply_of(b, line, x, times);

	for (uint32_t i = 0; i < count; i++)
		recorded += times[i];
	if (count < x->count || b->whole_turns)
		recorded = TURN;
	REQUIRE(b->at_work());
	lasted = b->finish();
	PASS(played_whole(b, line, x));
	REQUIRE(lasted >= x->pulse && lasted + SLACK >= recorded);
	REQUIRE(lasted <= x->pulse + SLACK || lasted <= recorded + SLACK);
	return (0);
}

/* A time of 0 says something else than a short one, so it has no slack. */
static bool
same_time(uint32_t got, uint32_t stated)
{
	if (stated == 0)
		return (got == 0);
	return (got != 0 && got + SLACK >= stated && got <= stated + SLACK);
}

static uint32_t
lends_reply(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	uint32_t times[TIMES];
	const uint32_t count = reply_of(b, line, x, times);
	smlm_lent_t lent;

	REQUIRE(open_answer(b, line, &lent) == 0);
	REQUIRE(lent.bytes != NULL && lent.length == 2 * count);
	for (uint32_t i = 0; i < count; i++)
		REQUIRE(same_time(lent.bytes[2 * i] |
		    (uint32_t)lent.bytes[2 * i + 1] << 8, times[i]));
	return (0);
}

static void
take(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	uint32_t times[TIMES];

	b->device->scopes[ANSWER].close(b->lines[line],
	    2 * reply_of(b, line, x, times));
}

/* The line's exchange has replied: its program takes the reply, once. */
static uint32_t
replied(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	REQUIRE(signaled(b, line));
	REQUIRE(exchange(b, line, 1, 1) == BUSY);
	PASS(lends_reply(b, line, x));
	take(b, line, x);
	PASS(nothing_to_take(b, line));
	/* What a program does itself, it is not told of. */
	REQUIRE(!signaled(b, line));
	return (0);
}

/* The recorder has nothing to do, and every pad is at rest. */
static uint32_t
rests(const smlm_pulse_t *b)
{
	REQUIRE(!b->at_work() && smlm_pulse_wire_rests(b->wire));
	return (0);
}

/* The line's exchange runs from its start to its reply, with no other waiting. */
static uint32_t
runs(const smlm_pulse_t *b, uint32_t line, const exchange_t *x)
{
	PASS(starts(b, line, x));
	PASS(finishes(b, line, x));
	PASS(rests(b));
	PASS(replied(b, line, x));
	return (0);
}

static uint32_t
begin(const smlm_pulse_t *b)
{
	b->renew();
	for (uint32_t line = 0; line < PULSE_LINES; line++) {
		(void)signaled(b, line);
		PASS(nothing_to_take(b, line));
		REQUIRE(!signaled(b, line));
	}
	PASS(rests(b));
	return (0);
}

/* A part that changes its line so many times, the first at once and then evenly. */
static exchange_t
even(uint32_t pulse, uint32_t count, uint32_t changes, uint32_t gap)
{
	exchange_t x = { .pulse = pulse, .count = count,
	    .play = { .count = changes } };

	for (uint32_t i = 0; i < changes; i++)
		x.play.at[i] = (i + 1) * gap;
	return (x);
}

/* --------------------------------------------------------------- the cases */

/* Each part gets its own pulse, and each program the times of its own part. */
static uint32_t
exchange_and_answer(const smlm_pulse_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(runs(b, LINE, &near_wall));
	PASS(runs(b, OTHER, &far_wall));
	PASS(runs(b, LINE, &far_wall));
	return (0);
}

/* A reply ends at the times asked for, though the part goes on. */
static uint32_t
ends_at_its_count(const smlm_pulse_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	for (uint32_t count = 1; count <= 5; count++) {
		const exchange_t x = even(10, count, 9, 40);

		PASS(runs(b, LINE, &x));
	}
	return (0);
}

/*
 * A reply ends with the turn's time where times are missing, without the stretch that
 * was under way: on a wire that never changes, in the middle of a list, and by a change
 * just before that time and one just behind it, whatever the length of the pulse.
 */
static uint32_t
ends_at_its_time(const smlm_pulse_t *b, uint32_t seed)
{
	static const exchange_t each[] = {
		{ 10, 2, { .count = 0 } },
		{ 10, 4, { .count = 1, .at = { 30000 } } },
		{ 10, 4, { .count = 3, .at = { 30000, 40000, TURN - 10 } } },
		{ 10, 4, { .count = 3, .at = { 30000, 40000, TURN + 10 } } },
		{ 40000, 4, { .count = 3, .at = { 30000, 40000, TURN + 10 } } },
	};

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(each) / sizeof(each[0]); i++)
		PASS(runs(b, LINE, &each[i]));
	return (0);
}

/* A reply that is whole while the pulse still plays waits for the pulse's end. */
static uint32_t
reply_before_the_pulse_ends(const smlm_pulse_t *b, uint32_t seed)
{
	static const exchange_t x = { 3000, 2,
	    { .count = 3, .at = { 700, 1400, 2100 } } };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, LINE, &x));
	b->play(2500);
	REQUIRE(b->at_work() && !signaled(b, LINE));
	PASS(waits(b, LINE));
	PASS(finishes(b, LINE, &x));
	PASS(rests(b));
	PASS(replied(b, LINE, &x));
	return (0);
}

/* A first time of 0 says that the pad was high, and the high stretch follows. */
static uint32_t
high_at_the_start(const smlm_pulse_t *b, uint32_t seed)
{
	static const exchange_t each[] = {
		{ 10, 3, { .high = true, .count = 3, .at = { 80, 500, 900 } } },
		{ 10, 1, { .high = true, .count = 1, .at = { 80 } } },
		{ 10, 2, { .high = true, .count = 0 } },
	};

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(each) / sizeof(each[0]); i++)
		PASS(runs(b, LINE, &each[i]));
	return (0);
}

/*
 * The longest pulse and the most times: a reply that fills the room, one that the
 * shortest stretches make, and one that is a time short of the whole.
 */
static uint32_t
most_of_both(const smlm_pulse_t *b, uint32_t seed)
{
	const exchange_t each[] = { even(LONGEST, TIMES, TIMES, 700),
	    even(LONGEST, TIMES, TIMES + 4, 10),
	    even(5, TIMES, TIMES + 4, 10), even(10, TIMES, TIMES - 1, 700) };

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(each) / sizeof(each[0]); i++) {
		PASS(runs(b, LINE, &each[i]));
		PASS(runs(b, OTHER, &each[i]));
	}
	return (0);
}

/* A pulse of 0 moves no pad, and a count of 0 has a reply of no time. */
static uint32_t
nothing_asked(const smlm_pulse_t *b, uint32_t seed)
{
	const exchange_t listens = even(0, 3, 3, 60), pulses = even(20, 0, 3, 5),
	    neither = even(0, 0, 3, 60);

	(void)seed;
	PASS(begin(b));
	PASS(runs(b, LINE, &listens));
	PASS(runs(b, LINE, &pulses));
	PASS(starts(b, LINE, &neither));
	PASS(waits(b, LINE));
	PASS(starts(b, OTHER, &near_wall));
	PASS(finishes(b, LINE, &neither));
	PASS(replied(b, LINE, &neither));
	PASS(finishes(b, OTHER, &near_wall));
	PASS(replied(b, OTHER, &near_wall));
	PASS(rests(b));
	return (0);
}

static uint32_t
refused(const smlm_pulse_t *b, uint32_t line)
{
	static const struct {
		uint32_t	pulse, count;
	} each[] = { { LONGEST + 1, 1 }, { TURN + 1, 1 }, { INT32_MAX, 1 },
	    { (uint32_t)-1, 1 }, { (uint32_t)INT32_MIN, 1 }, { 10, TIMES + 1 },
	    { 10, INT32_MAX }, { 10, (uint32_t)-1 }, { 10, (uint32_t)INT32_MIN },
	    { 10, 0x80000001 }, { (uint32_t)-1, (uint32_t)-1 } };

	for (uint32_t i = 0; i < sizeof(each) / sizeof(each[0]); i++)
		REQUIRE(exchange(b, line, each[i].pulse, each[i].count) ==
		    RANGE);
	return (0);
}

/*
 * What is asked for beyond the kind's bounds has its own case, whatever the line is
 * doing, moves no pad and leaves all as it was.
 */
static uint32_t
out_of_range(const smlm_pulse_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(refused(b, LINE));
	PASS(rests(b));
	REQUIRE(b->wire->pulses[LINE] == 0);
	PASS(starts(b, LINE, &near_wall));
	PASS(refused(b, LINE));
	PASS(finishes(b, LINE, &near_wall));
	PASS(refused(b, LINE));
	PASS(replied(b, LINE, &near_wall));
	return (0);
}

/* Times that the recorder could not keep are told once, their pulse whole. */
static uint32_t
loss_told(const smlm_pulse_t *b, uint32_t seed)
{
	static const uint32_t times[] = { 0, 5, 500, 1000 };
	const exchange_t x = even(10, TIMES, TIMES, 20);

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(times) / sizeof(times[0]); i++) {
		smlm_lent_t lent;

		PASS(starts(b, LINE, &x));
		b->play(times[i]);
		REQUIRE(b->lose());
		PASS(played_whole(b, LINE, &x));
		PASS(rests(b));
		REQUIRE(signaled(b, LINE));
		REQUIRE(exchange(b, LINE, 1, 1) == BUSY);
		REQUIRE(open_answer(b, LINE, &lent) == LOST);
		PASS(nothing_to_take(b, LINE));
		REQUIRE(!signaled(b, LINE));
		PASS(runs(b, LINE, &far_wall));
	}
	return (0);
}

/* One exchange at a time, from its acceptance to the taken reply. */
static uint32_t
busy_until_taken(const smlm_pulse_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(starts(b, LINE, &near_wall));
	PASS(waits(b, LINE));
	b->play(1000);
	PASS(waits(b, LINE));
	PASS(finishes(b, LINE, &near_wall));
	REQUIRE(signaled(b, LINE));
	REQUIRE(exchange(b, LINE, 1, 1) == BUSY);
	PASS(lends_reply(b, LINE, &near_wall));
	PASS(waits(b, LINE));
	take(b, LINE, &near_wall);
	PASS(runs(b, LINE, &far_wall));
	return (0);
}

/* The exchanges of two programs take turns, in the order of their acceptance. */
static uint32_t
in_turn(const smlm_pulse_t *b, uint32_t seed)
{
	const exchange_t next = even(15, 4, 4, 90);

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, LINE, &near_wall));
	PASS(starts(b, OTHER, &far_wall));
	PASS(finishes(b, LINE, &near_wall));
	REQUIRE(!signaled(b, OTHER));
	PASS(replied(b, LINE, &near_wall));
	PASS(starts(b, LINE, &next));
	PASS(finishes(b, OTHER, &far_wall));
	PASS(finishes(b, LINE, &next));
	PASS(replied(b, OTHER, &far_wall));
	PASS(replied(b, LINE, &next));
	PASS(rests(b));
	return (0);
}

/*
 * A part that never rests, whose turn ends at the times asked for, leaves nothing to the
 * next line's turn, which starts inside the report; nor to its own line's next one,
 * whose reply is shorter.
 */
static uint32_t
nothing_of_the_last_turn(const smlm_pulse_t *b, uint32_t seed)
{
	const exchange_t noise = even(10, TIMES, PULSE_CHANGES_MOST, 12);
	static const exchange_t silence = { 10, TIMES, { .count = 0 } };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, LINE, &noise));
	PASS(starts(b, OTHER, &silence));
	PASS(finishes(b, LINE, &noise));
	PASS(finishes(b, OTHER, &silence));
	PASS(replied(b, OTHER, &silence));
	PASS(replied(b, LINE, &noise));
	PASS(runs(b, LINE, &silence));
	PASS(runs(b, LINE, &near_wall));
	return (0);
}

/* A program that dawdles over a reply holds its own line, never the recorder. */
static uint32_t
callback_holds_no_recorder(const smlm_pulse_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(starts(b, LINE, &near_wall));
	PASS(finishes(b, LINE, &near_wall));
	(void)signaled(b, LINE);
	PASS(lends_reply(b, LINE, &near_wall));
	PASS(runs(b, OTHER, &far_wall));
	take(b, LINE, &near_wall);
	PASS(runs(b, LINE, &far_wall));
	return (0);
}

/*
 * The holder ends at every microsecond of a turn, whose reply is whole before its pulse
 * is over, and ends twice.  The pulse is played whole; until the report the next holder
 * can start nothing and is told nothing, and then it is signaled once and finds no
 * outcome.  An exchange that waits for its turn never has it where its holder has ended
 * too, and else has it next.
 */
static uint32_t
finished_behind_its_holder(const smlm_pulse_t *b, uint32_t seed)
{
	static const exchange_t x = { 40, 2, { .count = 2, .at = { 14, 30 } } };

	(void)seed;
	for (uint32_t i = 0; i < 2 * (x.pulse + 1); i++) {
		const bool both_end = i % 2 != 0;

		PASS(begin(b));
		PASS(starts(b, LINE, &x));
		PASS(starts(b, OTHER, &near_wall));
		b->play(i / 2);
		reset(b, LINE);
		reset(b, LINE);
		if (both_end)
			reset(b, OTHER);
		for (uint32_t at = i / 2; at <= x.pulse; at++) {
			b->play(at);
			PASS(waits(b, LINE));
		}
		REQUIRE(!signaled(b, LINE));
		PASS(finishes(b, LINE, &x));
		REQUIRE(signaled(b, LINE) && !signaled(b, OTHER));
		PASS(nothing_to_take(b, LINE));
		REQUIRE(b->at_work() == !both_end);
		if (!both_end) {
			PASS(finishes(b, OTHER, &near_wall));
			PASS(replied(b, OTHER, &near_wall));
		}
		REQUIRE(!signaled(b, LINE));
		PASS(runs(b, OTHER, &far_wall));
		PASS(runs(b, LINE, &near_wall));
	}
	return (0);
}

/* What the holder of a line has there when it ends, with no turn at the pad. */
typedef enum {
	NOTHING,
	REPLY_WAITS,
	REPLY_LENT,
	LOSS_WAITS,
	HOLDINGS
} holding_t;

static uint32_t
lead(const smlm_pulse_t *b, holding_t holding, const exchange_t *x)
{
	if (holding == NOTHING)
		return (0);
	PASS(starts(b, LINE, x));
	if (holding == LOSS_WAITS)
		REQUIRE(b->lose());
	else
		PASS(finishes(b, LINE, x));
	if (holding == REPLY_LENT)
		PASS(lends_reply(b, LINE, x));
	return (0);
}

/*
 * The next holder of a line meets nothing of the last one, whatever that had there: no
 * outcome and no time, and its first exchange is accepted at once.
 */
static uint32_t
reset_whenever(const smlm_pulse_t *b, uint32_t seed)
{
	const exchange_t x = even(10, TIMES, TIMES, 30);

	(void)seed;
	for (holding_t holding = NOTHING; holding < HOLDINGS; holding++) {
		PASS(begin(b));
		PASS(lead(b, holding, &x));
		(void)signaled(b, LINE);
		reset(b, LINE);
		reset(b, LINE);
		REQUIRE(!signaled(b, LINE));
		PASS(nothing_to_take(b, LINE));
		PASS(runs(b, LINE, &near_wall));
	}
	return (0);
}

/*
 * A sensor on one wire, asked as its sheet says by a pulse of 2 ms, which begins the
 * reply: one that answers whole, as a program reads it; none at all, or one that answers
 * behind the turn, which give the pulse alone; one that answers late, of whose answer the
 * reply has what ended within the turn; one that holds the wire low from its answer on;
 * and one that holds it low for good, which gives no time.  None of these is lost.  The
 * replies are stated here a second time, and say nothing of a line with a trigger.
 */
static uint32_t
part_on_the_lines_own_wire(const smlm_pulse_t *b, uint32_t seed)
{
	enum { PULSE = 2000 };
	static const struct {
		smlm_pulse_play_t	play;
		uint32_t		count;
		uint32_t		times[6];
	} each[] = {
		{ { .high = true, .count = 5, .at = { 2030, 2110, 2190, 2240, 2310 } },
		    6, { PULSE, 30, 80, 80, 50, 70 } },
		{ { .high = true, .count = 0 }, 1, { PULSE } },
		{ { .high = true, .count = 2, .at = { TURN + 20, TURN + 100 } }, 1,
		    { PULSE } },
		{ { .high = true, .count = 3, .at = { 65000, 65080, TURN + 20 } }, 3,
		    { PULSE, 63000, 80 } },
		{ { .high = true, .count = 1, .at = { 2030 } }, 2, { PULSE, 30 } },
		{ { .count = 0 }, 0, { 0 } },
	};

	(void)seed;
	PASS(begin(b));
	if (!smlm_pulse_wire_on_itself(b->wire, LINE))
		return (0);
	for (uint32_t i = 0; i < sizeof(each) / sizeof(each[0]); i++) {
		const exchange_t x = { PULSE, i == 0 ? 6 : TIMES, each[i].play };
		uint32_t times[TIMES];

		PASS(starts(b, LINE, &x));
		REQUIRE(reply_of(b, LINE, &x, times) == each[i].count);
		for (uint32_t at = 0; at < each[i].count; at++)
			REQUIRE(times[at] == each[i].times[at]);
		PASS(finishes(b, LINE, &x));
		PASS(rests(b));
		PASS(replied(b, LINE, &x));
	}
	/* The next exchange finds the wire as any other does. */
	PASS(runs(b, LINE, &near_wall));
	return (0);
}

/* ------------------------------------------------------------ a random run */

/* Where the exchange of a line is, as the run knows it. */
typedef enum {
	FREE,
	WAITING,
	RUNNING,
	REPLIED,
	READING,		/* the reply is lent */
	LOSS,			/* there to be told */
	LEAVING			/* nobody's, and at the pad */
} phase_t;

typedef struct {
	phase_t		phase;
	exchange_t	x;
} line_t;

typedef struct {
	const smlm_pulse_t	*recorder;
	uint32_t		 seed;
	line_t			 lines[PULSE_LINES];
} run_t;

static uint32_t
draw(uint32_t *seed, uint32_t below)
{
	*seed ^= *seed << 13;
	*seed ^= *seed >> 17;
	*seed ^= *seed << 5;
	return ((*seed >> 8) % below);
}

/* An exchange with a part of short stretches and a few long ones, or of none. */
static void
draw_exchange(uint32_t *seed, exchange_t *x)
{
	const uint32_t changes = draw(seed, PULSE_CHANGES_MOST + 1);
	uint32_t at = 0;

	*x = (exchange_t){ .pulse = draw(seed, 8) == 0 ? 0 :
	    draw(seed, draw(seed, 4) == 0 ? LONGEST + 1 : 2000),
	    .count = draw(seed, TIMES + 1),
	    .play = { .high = draw(seed, 8) == 0 } };
	for (uint32_t i = 0; i < changes; i++) {
		at += 10 + draw(seed, draw(seed, 16) == 0 ? 30000 : 100);
		/* A stretch behind the pulse, where the line has its own, is no shorter. */
		if (at > x->pulse && at < x->pulse + SLACK + 10)
			at = x->pulse + SLACK + 10;
		/* A time that ends with the turn may be in the reply or not. */
		if (at >= TURN - 10 && at <= TURN + 10)
			at = TURN + 11;
		x->play.at[x->play.count++] = at;
	}
}

/* The line whose turn it is, or PULSE_LINES. */
static uint32_t
turn_of(const run_t *run)
{
	uint32_t at = 0;

	while (at < PULSE_LINES && run->lines[at].phase != RUNNING &&
	    run->lines[at].phase != LEAVING)
		at++;
	return (at);
}

/* The one that waits starts where no turn is at a pad. */
static void
give_turn(run_t *run)
{
	if (turn_of(run) != PULSE_LINES)
		return;
	for (uint32_t i = 0; i < PULSE_LINES; i++) {
		if (run->lines[i].phase == WAITING) {
			run->lines[i].phase = RUNNING;
			return;
		}
	}
}

/* The line's program tries both operations and goes on where it can. */
static uint32_t
program_acts(run_t *run, uint32_t at)
{
	const smlm_pulse_t *b = run->recorder;
	line_t *line = &run->lines[at];
	smlm_lent_t lent;

	if (line->phase != FREE)
		REQUIRE(exchange(b, at, 1, 1) == BUSY);
	switch (line->phase) {
	case FREE:
		PASS(nothing_to_take(b, at));
		draw_exchange(&run->seed, &line->x);
		PASS(starts(b, at, &line->x));
		line->phase = WAITING;
		give_turn(run);
		break;
	case REPLIED:
		PASS(lends_reply(b, at, &line->x));
		line->phase = READING;
		break;
	case READING:
		PASS(nothing_to_take(b, at));
		take(b, at, &line->x);
		line->phase = FREE;
		break;
	case LOSS:
		REQUIRE(open_answer(b, at, &lent) == LOST);
		line->phase = FREE;
		break;
	case WAITING:
	case RUNNING:
	case LEAVING:
		PASS(nothing_to_take(b, at));
		break;
	}
	return (0);
}

/* The turn at the pad goes on or comes to its end, of which the line is told. */
static uint32_t
recorder_acts(run_t *run)
{
	const smlm_pulse_t *b = run->recorder;
	const uint32_t at = turn_of(run);
	line_t *line = &run->lines[at];

	if (at == PULSE_LINES)
		return (0);
	if (draw(&run->seed, 2) == 0) {
		b->play(draw(&run->seed, TURN));
		return (0);
	}
	if (draw(&run->seed, 4) == 0 && b->lose()) {
		PASS(played_whole(b, at, &line->x));
		line->phase = line->phase == RUNNING ? LOSS : FREE;
	} else {
		PASS(finishes(b, at, &line->x));
		line->phase = line->phase == RUNNING ? REPLIED : FREE;
	}
	give_turn(run);
	REQUIRE(signaled(b, at));
	return (0);
}

static void
holder_ends(run_t *run, uint32_t at)
{
	line_t *line = &run->lines[at];

	reset(run->recorder, at);
	line->phase = line->phase == RUNNING || line->phase == LEAVING ?
	    LEAVING : FREE;
}

/*
 * Two programs, their recorder and the ends of their holders, in any order: the pulse of
 * every accepted exchange is played once at most and whole, each has the one answer that
 * it came to and is told of it; no two pulses play at once; and no signal comes without
 * a cause.
 */
static uint32_t
at_random(const smlm_pulse_t *b, uint32_t seed)
{
	run_t run = { .recorder = b, .seed = seed | 1 };

	PASS(begin(b));
	for (uint32_t turn = 0; turn < TURNS; turn++) {
		const uint32_t what = draw(&run.seed, 32);
		const uint32_t line = what % PULSE_LINES;

		if (what < 2)
			holder_ends(&run, line);
		else if (what < 20)
			PASS(program_acts(&run, line));
		else
			PASS(recorder_acts(&run));
		REQUIRE(b->at_work() == (turn_of(&run) != PULSE_LINES));
		REQUIRE(b->wire->breach == PULSE_WIRE_HOLDS);
		for (uint32_t i = 0; i < PULSE_LINES; i++)
			REQUIRE(!signaled(b, i));
	}
	return (0);
}

const smlm_pulse_case_t smlm_pulse_cases[SMLM_PULSE_CASES] = {
	{ "exchange_and_answer", exchange_and_answer },
	{ "ends_at_its_count", ends_at_its_count },
	{ "ends_at_its_time", ends_at_its_time },
	{ "reply_before_the_pulse_ends", reply_before_the_pulse_ends },
	{ "high_at_the_start", high_at_the_start },
	{ "most_of_both", most_of_both },
	{ "nothing_asked", nothing_asked },
	{ "out_of_range", out_of_range },
	{ "loss_told", loss_told },
	{ "busy_until_taken", busy_until_taken },
	{ "in_turn", in_turn },
	{ "nothing_of_the_last_turn", nothing_of_the_last_turn },
	{ "callback_holds_no_recorder", callback_holds_no_recorder },
	{ "finished_behind_its_holder", finished_behind_its_holder },
	{ "reset_whenever", reset_whenever },
	{ "part_on_the_lines_own_wire", part_on_the_lines_own_wire },
	{ "at_random", at_random },
};
