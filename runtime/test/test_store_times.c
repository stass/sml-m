/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * When a save of kept values begins, in logical time: a program that changes its value
 * once, in every frame, or never; the allowance and its pace; and what a memory that
 * refuses an operation costs over many starts.
 */

#include <stdio.h>
#include <stdlib.h>

#include "smlmicro.h"
#include "store_board.h"
#include "unit.h"

enum {
	REST = SMLM_STORE_REST_MS,
	LATEST = SMLM_STORE_LATEST_MS,
	PACE = STORE_BOARD_PACE,
	ALLOWANCE = SMLM_STORE_ALLOWANCE,
	FRAME = 16,
	DAY = 24 * 60 * 60 * 1000,
	HOUR = DAY / 24,
};

static intmax_t
waits_for(const store_board_t *board)
{
	return ((intmax_t)smlm_store_wake(&board->store));
}

static intmax_t
written(const store_board_t *board)
{
	return ((intmax_t)board->written_at);
}

/* One change is one save, a rest later, and nothing more. */
static void
test_one_change(smlm_unit_t *unit)
{
	store_board_t *board = store_board_new();

	store_board_start(board, 1);
	store_board_run(board, 1000);
	store_board_set(board, 1);
	SMLM_CHECK_EQ(unit, waits_for(board), 1000 + REST);
	store_board_run(board, 1000 + REST - 1);
	SMLM_CHECK_EQ(unit, board->counts.erases + board->counts.writes, 0);
	store_board_run(board, HOUR);
	SMLM_CHECK_EQ(unit, board->counts.erases, 1);
	SMLM_CHECK_EQ(unit, board->counts.writes, 1);
	SMLM_CHECK_EQ(unit, written(board), 1000 + REST);
	free(board);
}

/* Fifty changes in a second are one save, a rest behind the last. */
static void
test_fifty_changes(smlm_unit_t *unit)
{
	store_board_t *board = store_board_new();

	store_board_start(board, 1);
	for (uint32_t i = 1; i <= 50; i++) {
		store_board_run(board, 20 * i);
		store_board_set(board, i);
	}
	store_board_run(board, HOUR);
	SMLM_CHECK_EQ(unit, board->counts.writes, 1);
	SMLM_CHECK_EQ(unit, written(board), 20 * 50 + REST);
	store_board_start(board, 1);
	SMLM_CHECK_EQ(unit, store_board_number(board), 50);
	free(board);
}

/*
 * A value changed in every frame for a day is saved every five seconds, from the first
 * frame behind a save on, while the allowance lasts, and then once for each pace.
 */
static void
test_every_frame(smlm_unit_t *unit)
{
	store_board_t *board = store_board_new();
	uint64_t last = 0, between;
	uint32_t saves = 0, paced = 0;

	store_board_start(board, 1);
	for (uint32_t t = FRAME; t <= DAY; t += FRAME) {
		store_board_run(board, t);
		if (board->counts.writes != saves) {
			SMLM_CHECK_EQ(unit, board->counts.writes, saves + 1);
			saves++;
			between = board->written_at - last;
			last = board->written_at;
			if (paced == 0 && between <= LATEST + FRAME) {
				SMLM_CHECK(unit, between >= LATEST);
			} else {
				/* The first of them still has a part of a pace. */
				SMLM_CHECK(unit, between <= PACE);
				SMLM_CHECK(unit, paced == 0 || between == PACE);
				paced++;
			}
		}
		store_board_set(board, t);
	}
	SMLM_CHECK(unit, saves - paced >= ALLOWANCE);
	SMLM_CHECK(unit, saves <= ALLOWANCE + DAY / PACE + 1);
	SMLM_CHECK(unit, saves >= DAY / PACE);
	free(board);
}

/* Sixteen saves go behind a start; the next waits until a pace has passed since the first. */
static void
test_allowance(smlm_unit_t *unit)
{
	store_board_t *board = store_board_new();
	intmax_t first = 0;

	store_board_start(board, 1);
	for (uint32_t i = 1; i <= ALLOWANCE; i++) {
		const intmax_t changed = (intmax_t)board->now;

		store_board_set(board, i);
		store_board_settle(board);
		SMLM_CHECK_EQ(unit, board->counts.writes, i);
		SMLM_CHECK_EQ(unit, written(board), changed + REST);
		if (i == 1)
			first = written(board);
	}
	store_board_set(board, ALLOWANCE + 1);
	store_board_settle(board);
	SMLM_CHECK_EQ(unit, board->counts.writes, ALLOWANCE + 1);
	SMLM_CHECK_EQ(unit, written(board), first + PACE);

	/* It gathers no more than it has at a start. */
	store_board_run(board, DAY);
	board->counts = (store_counts_t){ 0 };
	for (uint32_t i = 0; board->now < DAY + PACE; i++) {
		store_board_set(board, 100 + i);
		store_board_settle(board);
	}
	SMLM_CHECK_EQ(unit, board->counts.writes, ALLOWANCE + 1);
	free(board);
}

/* A value that changes while its save is out is in the next, and not in that one. */
static void
test_change_while_out(smlm_unit_t *unit)
{
	store_board_t *board = store_board_new();
	smlm_range_op_t op;

	store_board_start(board, 1);
	store_board_set(board, 1);
	store_board_settle(board);
	store_board_set(board, 2);
	board->now += REST;
	op = smlm_store_next(&board->store, board->now);
	SMLM_CHECK_EQ(unit, op.work, SMLM_RANGE_WRITE);
	store_board_set(board, 3);
	SMLM_CHECK(unit, smlm_store_wake(&board->store) == SMLM_NEVER);
	SMLM_CHECK_EQ(unit, smlm_store_next(&board->store, board->now).work,
	    SMLM_RANGE_NOTHING);
	range_memory_completes(&board->memory, &op, 0);
	smlm_store_ended(&board->store, true);
	SMLM_CHECK_EQ(unit, waits_for(board), (intmax_t)board->now + REST);

	/* A cut before the next save leaves the one that was out. */
	store_board_start(board, 1);
	SMLM_CHECK_EQ(unit, store_board_number(board), 2);
	free(board);
}

/* A start after which nothing is set waits for nothing, whatever it read. */
static void
test_start_alone(smlm_unit_t *unit)
{
	store_board_t *board = store_board_new();

	store_board_start(board, 1);
	SMLM_CHECK(unit, smlm_store_wake(&board->store) == SMLM_NEVER);
	store_board_set(board, 1);
	store_board_settle(board);

	board->counts = (store_counts_t){ 0 };
	store_board_start(board, 1);
	SMLM_CHECK_EQ(unit, store_board_number(board), 1);
	SMLM_CHECK(unit, smlm_store_wake(&board->store) == SMLM_NEVER);
	store_board_run(board, DAY);
	SMLM_CHECK_EQ(unit, board->counts.erases + board->counts.writes, 0);
	free(board);
}

/*
 * A start whose value changes all the time over a memory that refuses one kind of
 * operation has the one that is refused and nothing behind it.
 */
static void
test_refused(smlm_unit_t *unit)
{
	static const struct {
		smlm_range_work_t	refuses;
		bool			reads_erased;
		store_counts_t		has;	/* of each start */
	} kinds[] = {
		{ SMLM_RANGE_READ, false, { .reads = 1 } },
		{ SMLM_RANGE_ERASE, false,
		    { .reads = RANGE_CELLS, .erases = 1 } },
		{ SMLM_RANGE_ERASE, true,
		    { .reads = RANGE_CELLS, .erases = 1 } },
		{ SMLM_RANGE_WRITE, false,
		    { .reads = RANGE_CELLS, .erases = 1, .writes = 1 } },
	};
	enum { KINDS = sizeof(kinds) / sizeof(kinds[0]) };
	store_board_t *board = store_board_new();
	store_counts_t counts;

	store_board_start(board, 1);
	store_board_set(board, 1);
	store_board_settle(board);
	for (uint32_t i = 0; i < 3 * KINDS; i++) {
		board->refuses = kinds[i % KINDS].refuses;
		board->reads_erased = kinds[i % KINDS].reads_erased;
		board->counts = (store_counts_t){ 0 };
		store_board_start(board, 1);
		for (uint32_t t = 0; t < HOUR; t += 1000) {
			store_board_run(board, t);
			store_board_set(board, t + 2);
		}
		counts = board->counts;

		/* The newest snapshot is there still, whatever was tried. */
		board->refuses = SMLM_RANGE_NOTHING;
		store_board_start(board, 1);
		SMLM_CHECK_EQ(unit, store_board_number(board), 1);
		SMLM_CHECK_EQ(unit, counts.reads, kinds[i % KINDS].has.reads);
		SMLM_CHECK_EQ(unit, counts.erases, kinds[i % KINDS].has.erases);
		SMLM_CHECK_EQ(unit, counts.writes, kinds[i % KINDS].has.writes);
	}
	free(board);
}

/*
 * A year of twenty starts a day, each with power for some time and a value that changes
 * whenever it was saved.  Each start that saves erases a unit, a second one at the most
 * where it saves more often than that one has slots, and beyond these one for each sixteen
 * paces of power.  Every fourth start sets nothing, and erases none.
 */
static void
test_year(smlm_unit_t *unit)
{
#ifndef SMLM_SANITIZED
	enum { STARTS = 365 * 20 };
#else
	enum { STARTS = 20 };
#endif
	store_board_t *board = store_board_new();
	uint64_t powered = 0;
	uint32_t erases = 0, units_begun = 0;

	for (uint32_t i = 0; i < STARTS; i++) {
		const uint64_t end = (uint64_t)(i % 20) * 60 * 1000;

		board->counts = (store_counts_t){ 0 };
		store_board_start(board, 1);
		while (i % 4 != 3 && board->now < end) {
			store_board_set(board, store_board_number(board) + 1);
			store_board_run(board, smlm_store_wake(&board->store));
		}
		store_board_run(board, end);

		if (board->counts.writes == 0) {
			SMLM_CHECK_EQ(unit, board->counts.erases, 0);
			continue;
		}
		powered += end;
		erases += board->counts.erases;
		units_begun += board->counts.writes > SMLM_STORE_SLOTS ? 2 : 1;
		SMLM_CHECK(unit, erases <= units_begun +
		    powered / ((uint64_t)PACE * SMLM_STORE_SLOTS));
	}
	SMLM_CHECK(unit, erases > STARTS / 2);
	free(board);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_one_change),
	SMLM_UNIT_CASE(test_fifty_changes),
	SMLM_UNIT_CASE(test_every_frame),
	SMLM_UNIT_CASE(test_allowance),
	SMLM_UNIT_CASE(test_change_while_out),
	SMLM_UNIT_CASE(test_start_alone),
	SMLM_UNIT_CASE(test_refused),
	SMLM_UNIT_CASE(test_year),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
