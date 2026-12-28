/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses over a model of its part of the chip, whose state
 * machines execute the driver's own program: the replies of the parts it is made for,
 * at their usual, least and greatest times; wires that stand still or never do; and
 * the end of a turn, whatever is still at work then.
 */

#include <stdint.h>
#include <string.h>

#include "recorder.h"
#include "recorder_model.h"
#include "unit.h"
#include "unit_turn.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	LINE = 14, TRIGGER = 15, OTHER = 7,
	ROOM = SMLM_PULSE_TIMES,
	GUARD = 0xa5a5,
	US = 1000,
	SLACK_US = SMLM_PULSE_SLACK,	/* what a pulse and a time may be off by */
	/* What the rest of the entries take behind the turn's time, and the handler. */
	END_NS = 100 * US,
	LONG_ENOUGH = 80000 * US
};
#define	TURN_NS		((uint64_t)SMLM_PULSE_TURN * US)

/* A line's pads: the one that is listened to, and the pulse's, which may be the same. */
typedef struct pads {
	uint32_t	heard, played;
} pads_t;
static const pads_t answers_itself = { .heard = LINE, .played = LINE };
static const pads_t has_trigger = { .heard = LINE, .played = TRIGGER };
static const pads_t another = { .heard = OTHER, .played = OTHER };

/*
 * A turn on a line, which native code asks for: the pulse in microseconds, the most times
 * asked for, and the room for them.
 */
typedef struct turn {
	pads_t		 line;
	uint32_t	 pulse_us;
	uint32_t	 count;
	uint16_t	*times;
} turn_t;

/* What the part at the line does: it changes at each of these times of the turn. */
static struct {
	bool		pulls_first;
	uint64_t	changes[2 * ROOM];
	uint32_t	count;
} part;

/* The room of a turn, between two words that no turn may write. */
typedef struct guarded {
	uint16_t	before;
	uint16_t	times[ROOM];
	uint16_t	behind;
} guarded_t;
static guarded_t first_room, next_room;

/* What the last turn's report found. */
static struct {
	uint32_t	ends;
	struct {
		uint32_t	count;
		bool		lost;
	} reply;
	uint64_t	at;
	bool		settled;
	recorder_pad_t	pads[RECORDER_MODEL_PADS];
} seen;

static void
reported(smlm_bus_client_t *client, uint32_t answer)
{
	seen.ends++;
	seen.reply.lost = answer != SMLM_BUS_LENT;
	seen.reply.count = seen.reply.lost ? 0 : client->count / (uint32_t)sizeof(uint16_t);
	seen.at = recorder_model.now;
	seen.settled = recorder_model_settled();
	memcpy(seen.pads, recorder_model.pads, sizeof(seen.pads));
}

/* The turn's line, whose place the caller has, as a load configures it. */
static void
configure(smlm_pulse_line_t *line, const turn_t *turn)
{
	*line = (smlm_pulse_line_t){ .client = { .bus = &smlm_rp2_recorder_unit,
	    .bytes = (uint8_t *)turn->times, .told = reported,
	    .size = ROOM * sizeof(uint16_t), .part = turn->line.heard },
	    .played = turn->line.played };
	smlm_rp2_recorder_attach(line);
}

static void
ask(smlm_pulse_line_t *line, const turn_t *turn)
{
	smlm_lent_t lent;

	(void)smlm_bus_lend_room(&line->client,
	    turn->count * (uint32_t)sizeof(uint16_t), &lent);
	turn->times[0] = (uint16_t)turn->pulse_us;
	smlm_bus_accept(&line->client, sizeof(uint16_t), 0);
}

/* ------------------------------------------------------------- the part's doings */

static bool
part_pulls(uint32_t pad, uint64_t ns)
{
	bool pulls = part.pulls_first;

	if (pad != LINE)
		return (false);
	for (uint32_t i = 0; i < part.count && part.changes[i] <= ns; i++)
		pulls = !pulls;
	return (pulls);
}

/* The machine and a quick channel, with a part that does nothing but pull or not. */
static void
renew(bool pulls_first)
{
	memset(&part, 0, sizeof(part));
	memset(&seen, 0, sizeof(seen));
	part.pulls_first = pulls_first;
	recorder_model_reset();
	recorder_model.part_pulls = part_pulls;
}

/* One more change, so long behind the last. */
static void
then(uint64_t ns)
{
	const uint64_t last = part.count > 0 ? part.changes[part.count - 1] : 0;

	if (part.count < COUNT(part.changes))
		part.changes[part.count++] = last + ns;
}

static bool
flickers(uint32_t pad, uint64_t ns)
{
	return (pad == LINE && ns / 700 % 2 == 0);
}

/* As above, but a change in each microsecond that no two looks miss. */
static bool
changes_at_each_look(uint32_t pad, uint64_t ns)
{
	return (pad == LINE && ns / US % 2 == 0);
}

/* ------------------------------------------------------------------- one turn */

static turn_t
turn_of(pads_t line, uint32_t pulse_us, uint32_t count, guarded_t *room)
{
	room->before = room->behind = GUARD;
	for (uint32_t i = 0; i < ROOM; i++)
		room->times[i] = GUARD;
	return ((turn_t){ .line = line, .pulse_us = pulse_us,
	    .count = count, .times = room->times });
}

/* What holds at every end, whatever the wire did. */
static void
check_end(smlm_unit_t *unit, const turn_t *turn, const guarded_t *room)
{
	const recorder_pad_t *const played = &seen.pads[turn->line.played];

	SMLM_CHECK(unit, seen.settled);
	SMLM_CHECK(unit, seen.at <= TURN_NS + END_NS + recorder_model.handler_ns);
	SMLM_CHECK(unit, seen.reply.count <= turn->count);
	SMLM_CHECK_EQ(unit, room->before, GUARD);
	SMLM_CHECK_EQ(unit, room->behind, GUARD);
	/* The pulse was stated in the first. */
	for (uint32_t i = turn->count > 0 ? turn->count : 1; i < ROOM; i++)
		SMLM_CHECK_EQ(unit, room->times[i], GUARD);
	SMLM_CHECK(unit, !seen.pads[turn->line.heard].driven_high);
	SMLM_CHECK_EQ(unit, played->pulses, turn->pulse_us > 0);
	if (turn->pulse_us > 0) {
		const uint64_t least = (uint64_t)turn->pulse_us * US;

		SMLM_CHECK(unit, played->to >= played->from + least);
		SMLM_CHECK(unit, played->to <=
		    played->from + least + SLACK_US * US);
	}
}

/* A whole turn, alone, with one interrupt. */
static void
play(smlm_unit_t *unit, pads_t line, uint32_t pulse_us, uint32_t count)
{
	const turn_t turn = turn_of(line, pulse_us, count, &first_room);
	smlm_pulse_line_t place;

	seen.ends = 0;
	recorder_model.interrupts = 0;
	configure(&place, &turn);
	ask(&place, &turn);
	recorder_model_pass(LONG_ENOUGH + recorder_model.handler_ns);
	SMLM_CHECK_EQ(unit, seen.ends, 1);
	SMLM_CHECK_EQ(unit, recorder_model.interrupts, 1);
	check_end(unit, &turn, &first_room);
}

/* The reply is of so many times, the first room's place at being so long. */
static void
check_count(smlm_unit_t *unit, uint32_t count)
{
	SMLM_CHECK(unit, !seen.reply.lost);
	SMLM_CHECK_EQ(unit, seen.reply.count, count);
}

static void
check_time(smlm_unit_t *unit, uint32_t at, uint64_t ns)
{
	const uint64_t got = (uint64_t)first_room.times[at] * US;

	SMLM_CHECK(unit, at < seen.reply.count);
	SMLM_CHECK(unit, got <= ns + SLACK_US * US);
	SMLM_CHECK(unit, got + SLACK_US * US >= ns);
}

/* The times from the place at on are those between the part's changes from one on. */
static void
check_changes(smlm_unit_t *unit, uint32_t at, uint32_t from)
{
	for (uint32_t i = from; i < part.count; i++, at++)
		check_time(unit, at, part.changes[i] -
		    (i == 0 ? 0 : part.changes[i - 1]));
}

static bool
ended_at(uint64_t ns)
{
	return (seen.at + SLACK_US * US >= ns && seen.at <= ns + END_NS);
}

/* ------------------------------------------------------------------- the parts */

/* A sensor of temperature and humidity: its sheet's times in nanoseconds. */
typedef struct dht {
	uint32_t	pulse_us, waits, begins, zero, one, low;
	bool		ends_low;	/* the last bit's high ends by the part */
} dht_t;

static void
test_dht(smlm_unit_t *unit)
{
	static const dht_t sheets[] = {
		{ 2000, 30000, 80000, 27000, 70000, 50000, true },
		{ 1000, 20000, 75000, 26000, 65000, 45000, true },
		{ 10000, 40000, 85000, 28000, 75000, 55000, true },
		{ 20000, 30000, 80000, 27000, 70000, 50000, true },
		{ 2000, 30000, 80000, 27000, 70000, 50000, false } };

	for (uint32_t i = 0; i < COUNT(sheets); i++) {
		const dht_t *const sheet = &sheets[i];
		const uint32_t times = sheet->ends_low ? ROOM : ROOM - 1;

		renew(false);
		/* The part waits from the end of the pulse as the pad has it. */
		then((uint64_t)(sheet->pulse_us + 1) * US + sheet->waits);
		then(sheet->begins);
		then(sheet->begins);
		for (uint32_t bit = 0; bit < 40; bit++) {
			then(sheet->low);
			if (bit < 39 || sheet->ends_low)
				then(0xa5c3f096ull >> bit % 32 & 1 ?
				    sheet->one : sheet->zero);
		}
		play(unit, answers_itself, sheet->pulse_us, ROOM);
		check_count(unit, times);
		check_time(unit, 0, (uint64_t)sheet->pulse_us * US);
		check_time(unit, 1, sheet->waits);
		check_changes(unit, 2, 1);
		SMLM_CHECK(unit, ended_at(sheet->ends_low ?
		    part.changes[part.count - 1] : TURN_NS));
	}
}

/* An echo, from its trigger's pulse of 10 us on. */
static void
test_echo(smlm_unit_t *unit)
{
	static const uint32_t echoes[] = { 116, 5800, 23200, 38000 };

	for (uint32_t i = 0; i < COUNT(echoes); i++) {
		renew(true);
		then(460 * US + 300);
		then((uint64_t)echoes[i] * US);
		play(unit, has_trigger, 10, 2);
		check_count(unit, 2);
		check_changes(unit, 0, 0);
		SMLM_CHECK(unit, ended_at(part.changes[1]));
	}
	/* No echo; and one under way since an earlier pulse. */
	renew(true);
	play(unit, has_trigger, 10, 2);
	check_count(unit, 0);
	SMLM_CHECK(unit, ended_at(TURN_NS));
	renew(false);
	then(700 * US);
	play(unit, has_trigger, 10, 2);
	check_count(unit, 2);
	SMLM_CHECK_EQ(unit, first_room.times[0], 0);
	check_time(unit, 1, 700 * US);
}

/* A whole reply of the shortest stretches, wherever they fall between two looks. */
static void
test_shortest(smlm_unit_t *unit)
{
	for (uint32_t ns = 0; ns < US; ns += 90) {
		renew(true);
		then(20 * US + ns);
		for (uint32_t i = 1; i < ROOM; i++)
			then(10 * US + (i % 3 == 0 ? 130 : 0));
		play(unit, has_trigger, 10, ROOM);
		check_count(unit, ROOM);
		check_changes(unit, 0, 0);
	}
}

/* ----------------------------------------------------- wires of no part, and the end */

static void
test_still(smlm_unit_t *unit)
{
	/* Nothing wired: the pulse as the pad had it, and no more. */
	renew(false);
	play(unit, answers_itself, 2000, ROOM);
	check_count(unit, 1);
	check_time(unit, 0, 2000 * US);
	SMLM_CHECK(unit, ended_at(TURN_NS));
	/* Stuck low, with and without a trigger. */
	renew(true);
	play(unit, answers_itself, 2000, ROOM);
	check_count(unit, 0);
	SMLM_CHECK(unit, ended_at(TURN_NS));
	play(unit, has_trigger, 10, ROOM);
	check_count(unit, 0);
	/* Stuck high. */
	renew(false);
	play(unit, has_trigger, 10, ROOM);
	check_count(unit, 1);
	SMLM_CHECK_EQ(unit, first_room.times[0], 0);
	SMLM_CHECK(unit, ended_at(TURN_NS));
}

/* A wire that changes without end, for a channel that keeps up and one that does not. */
static void
test_restless(smlm_unit_t *unit)
{
	renew(false);
	recorder_model.part_pulls = flickers;
	play(unit, has_trigger, 10, ROOM);
	SMLM_CHECK(unit, !seen.reply.lost);
	recorder_model.part_pulls = changes_at_each_look;
	play(unit, has_trigger, 10, ROOM);
	check_count(unit, ROOM);
	SMLM_CHECK(unit, ended_at(ROOM * US));
	/* Slower than the wire: no times, and an end all the same. */
	recorder_model.carry_every_ns = 5 * US;
	play(unit, has_trigger, 10, ROOM);
	SMLM_CHECK(unit, seen.reply.lost);
	SMLM_CHECK_EQ(unit, seen.reply.count, 0);
	SMLM_CHECK_EQ(unit, recorder_model.fullest, 4);
	SMLM_CHECK(unit, ended_at((ROOM - 5) * 5 * US));
	/* The turn behind a lost one is none. */
	recorder_model.carry_every_ns = 0;
	play(unit, has_trigger, 10, ROOM);
	check_count(unit, ROOM);
}

/*
 * The channel stands still for a while: up to four times wait, and a fifth is lost.
 * The marks behind the turn's time wait as long as times do at each look.
 */
static void
test_full_queue(smlm_unit_t *unit)
{
	renew(false);
	recorder_model.pause_from = TURN_NS;
	recorder_model.pause_to = TURN_NS + 3 * US + 500;
	play(unit, answers_itself, 2000, ROOM);
	check_count(unit, 1);
	for (uint32_t waiting = 3; waiting <= 5; waiting++) {
		renew(true);
		for (uint32_t i = 0; i < ROOM; i++)
			then(20 * US);
		recorder_model.pause_from = 190 * US;
		recorder_model.pause_to = (190 + 20 * waiting) * US;
		play(unit, has_trigger, 10, ROOM);
		if (waiting == 5) {
			SMLM_CHECK(unit, seen.reply.lost);
			SMLM_CHECK_EQ(unit, seen.reply.count, 0);
			continue;
		}
		check_count(unit, ROOM);
		check_changes(unit, 0, 0);
		SMLM_CHECK_EQ(unit, recorder_model.fullest, waiting);
	}
}

/* Changes just before and just behind the turn's time, whenever the handler runs. */
static void
test_cut(smlm_unit_t *unit)
{
	static const uint32_t delays[] = { 0, 3, 40, 900, 9000 };

	for (uint32_t i = 0; i < COUNT(delays); i++) {
		renew(true);
		then(30000 * US);
		then(TURN_NS - 30000 * US - 3 * US);
		then(5 * US);
		then(20 * US);
		recorder_model.handler_ns = (uint64_t)delays[i] * US;
		play(unit, has_trigger, 10, ROOM);
		check_count(unit, 2);
		check_time(unit, 0, 30000 * US);
		check_time(unit, 1, part.changes[1] - part.changes[0]);
	}
}

/* A reply that is whole while the pulse still plays waits for its end. */
static void
test_pulse_outlasts(smlm_unit_t *unit)
{
	static const uint32_t pulses[] = { 5000, SMLM_PULSE_LONGEST };

	for (uint32_t i = 0; i < COUNT(pulses); i++) {
		renew(true);
		then(100 * US);
		then(200 * US);
		play(unit, has_trigger, pulses[i], 2);
		check_count(unit, 2);
		check_changes(unit, 0, 0);
		SMLM_CHECK(unit, ended_at((uint64_t)pulses[i] * US));
	}
	/* The longest that a line answers itself. */
	renew(false);
	play(unit, answers_itself, SMLM_PULSE_LONGEST, ROOM);
	check_count(unit, 1);
	check_time(unit, 0, (uint64_t)SMLM_PULSE_LONGEST * US);
}

/* No pulse, no times, and neither. */
static void
test_nothing_asked(smlm_unit_t *unit)
{
	renew(false);
	play(unit, answers_itself, 2000, 0);
	check_count(unit, 0);
	SMLM_CHECK(unit, ended_at(2000 * US));
	play(unit, has_trigger, 1, 0);
	SMLM_CHECK(unit, ended_at(US));
	play(unit, answers_itself, 0, 0);
	check_count(unit, 0);
	SMLM_CHECK(unit, ended_at(0));
	play(unit, answers_itself, 0, ROOM);
	check_count(unit, 1);
	SMLM_CHECK_EQ(unit, first_room.times[0], 0);
	SMLM_CHECK(unit, ended_at(TURN_NS));
}

/*
 * A turn of another line begins inside the report of one whose last entries were still
 * on their way at its end, times or marks: neither has a time of the other, and the
 * first one's interrupt, which stayed pending, does not end the second.
 */
static void
test_next_turn(smlm_unit_t *unit)
{
	static const uint32_t asked[] = { 5, ROOM };

	for (uint32_t i = 0; i < COUNT(asked); i++) {
		const turn_t first = turn_of(has_trigger, 10, asked[i], &first_room);
		const turn_t other = turn_of(another, 300, 3, &next_room);
		smlm_pulse_line_t place, next;

		renew(true);
		for (uint32_t change = 0; change < 40; change++)
			then(50 * US);
		if (asked[i] == ROOM) {
			/* The last of the marks wait in the queue. */
			recorder_model.pause_from = TURN_NS + 42 * US;
			recorder_model.pause_to = TURN_NS + 48 * US;
		} else {
			recorder_model.carry_ns = 7 * US;
		}
		recorder_model.stays_pending = true;
		configure(&place, &first);
		configure(&next, &other);
		ask(&place, &first);
		ask(&next, &other);
		for (uint32_t us = 0; seen.ends == 0 && us < 2 * SMLM_PULSE_TURN;
		    us++)
			recorder_model_pass(US);
		SMLM_CHECK_EQ(unit, seen.ends, 1);
		SMLM_CHECK(unit, seen.settled);
		check_count(unit, asked[i] == ROOM ? 40 : asked[i]);
		for (uint32_t time = 0; time < seen.reply.count; time++)
			check_time(unit, time, 50 * US);
		SMLM_CHECK_EQ(unit, first_room.behind, GUARD);
		for (uint32_t time = first.count; time < ROOM; time++)
			SMLM_CHECK_EQ(unit, first_room.times[time], GUARD);
		recorder_model_pass(LONG_ENOUGH);
		SMLM_CHECK_EQ(unit, seen.ends, 2);
		/* The one that stayed pending, too. */
		SMLM_CHECK_EQ(unit, recorder_model.interrupts, 3);
		check_end(unit, &other, &next_room);
		check_count(unit, 1);
		SMLM_CHECK(unit, next_room.times[0] >= 300 - SLACK_US &&
		    next_room.times[0] <= 300 + SLACK_US);
	}
}

/* A turn is too old at a second and no sooner, and one that has ended never is. */
static void
test_turn_stands(smlm_unit_t *unit)
{
	const uint64_t second = 1000000ull * US;
	const turn_t turn = turn_of(has_trigger, 10, 2, &first_room);
	smlm_pulse_line_t place;

	renew(true);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	play(unit, has_trigger, 10, 2);
	recorder_model_pass(second);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	recorder_model.handler_ns = 2 * second;
	configure(&place, &turn);
	/* One that begins now is not old, at an even microsecond and at an odd one. */
	for (uint32_t i = 0; i < 2; i++) {
		recorder_model.before += US;
		smlm_rp2_turn_begins(SMLM_RP2_TURN_PULSES);
		SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	}
	ask(&place, &turn);
	recorder_model_pass(second - 10 * US);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	recorder_model_pass(20 * US);
	SMLM_CHECK(unit, smlm_rp2_turn_stands());
	recorder_model_pass(2 * second);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_dht),
	SMLM_UNIT_CASE(test_echo),
	SMLM_UNIT_CASE(test_shortest),
	SMLM_UNIT_CASE(test_still),
	SMLM_UNIT_CASE(test_restless),
	SMLM_UNIT_CASE(test_full_queue),
	SMLM_UNIT_CASE(test_cut),
	SMLM_UNIT_CASE(test_pulse_outlasts),
	SMLM_UNIT_CASE(test_nothing_asked),
	SMLM_UNIT_CASE(test_next_turn),
	SMLM_UNIT_CASE(test_turn_stands),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
