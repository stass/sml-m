/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The writer of the log of rows in logical time, over a Pico's range: when a page is
 * written and with which rows, what becomes of a row that no page takes, what each thing
 * costs in operations, and the end of writing.  What stands in the range afterwards is read
 * by the reader that smlm fetch has.
 */

#include <stdlib.h>
#include <string.h>

#include "rows_bytes.h"
#include "rows_log.h"
#include "smlm_slot.h"
#include "smlmicro.h"
#include "unit.h"

#define	NAME(name)	{ (const uint8_t *)(name), sizeof(name) - 1 }
#define	MINUTE		(UINT64_C(60) * HZ)
#define	HOUR		(60 * MINUTE)

enum {
	HZ = 1000000,
	UNITS = SMLM_SLOT_RP2040_ROWS_UNITS,
	PAGES = SMLM_ROWS_UNIT_PAGES,
};

static const smlm_rows_head_t climate = {
	.project = NAME("logger"),
	.table = NAME("readings"),
	.columns = { NAME("temperature"), NAME("humidity") },
	.column_count = 2,
};

static const smlm_rows_head_t wide = {
	.project = NAME("rig"),
	.table = NAME("all"),
	.columns = { NAME("a"), NAME("b"), NAME("c"), NAME("d"), NAME("e"), NAME("f"),
	    NAME("g"), NAME("h") },
	.column_count = 8,
};

typedef struct counts {
	uint32_t	reads;
	uint32_t	erases;
	uint32_t	writes;
} counts_t;

/* A board that carries out each operation at once, but for a kind that it refuses. */
typedef struct board {
	smlm_rows_page_t	pages[UNITS * PAGES];
	smlm_rows_log_t		log;
	uint64_t		now;
	counts_t		counts;
	smlm_range_work_t	refuses;	/* SMLM_RANGE_NOTHING: none */
} board_t;

static board_t *
board_new(const smlm_rows_head_t *table)
{
	board_t *board = calloc(1, sizeof(*board));

	if (board == NULL)
		abort();
	memset(board->pages, 0xff, sizeof(board->pages));
	board->refuses = SMLM_RANGE_NOTHING;
	smlm_rows_log_begin(&board->log, table, UNITS, HZ);
	return (board);
}

static void
start_again(board_t *board, const smlm_rows_head_t *table)
{
	board->now = 0;
	board->counts = (counts_t){ 0 };
	smlm_rows_log_begin(&board->log, table, UNITS, HZ);
}

static void
carry_out(board_t *board, const smlm_range_op_t *op)
{
	smlm_rows_page_t *page = &board->pages[op->unit * PAGES + op->slot];
	const bool succeeds = op->work != board->refuses;

	switch (op->work) {
	case SMLM_RANGE_NOTHING:
		return;
	case SMLM_RANGE_READ:
		board->counts.reads++;
		memcpy(op->to, page, sizeof(*page));
		break;
	case SMLM_RANGE_ERASE:
		board->counts.erases++;
		if (succeeds)
			memset(page, 0xff, PAGES * sizeof(*page));
		break;
	case SMLM_RANGE_WRITE:
		board->counts.writes++;
		if (succeeds)
			memcpy(page, op->from, sizeof(*page));
		break;
	}
	smlm_rows_log_ended(&board->log, succeeds);
}

/* The time goes on to until, and each operation is carried out when it is due. */
static void
run(board_t *board, uint64_t until)
{
	smlm_range_op_t op;
	uint64_t wake;

	while ((wake = smlm_rows_log_wake(&board->log)) <= until) {
		if (wake > board->now)
			board->now = wake;
		op = smlm_rows_log_next(&board->log, board->now);
		carry_out(board, &op);
	}
	board->now = until;
}

/* Adds a row of its own place, number, in each column. */
static smlm_rows_add_t
add(board_t *board, int32_t number)
{
	int32_t numbers[SMLM_ROWS_COLUMNS_MOST];

	for (uint32_t i = 0; i < SMLM_ROWS_COLUMNS_MOST; i++)
		numbers[i] = number;
	return (smlm_rows_log_add(&board->log, numbers, board->now));
}

/* A walk over the board's range that stands before its table's first row. */
static smlm_rows_walk_t
fetch(const board_t *board)
{
	smlm_rows_walk_t walk = smlm_rows_walk(
	    &(smlm_rows_range_t){ .pages = board->pages, .units = UNITS });

	smlm_rows_next_table(&walk);
	return (walk);
}

static uint32_t
rows_written(const board_t *board)
{
	smlm_rows_walk_t walk = fetch(board);
	smlm_rows_row_t row;
	uint32_t count = 0;

	while (smlm_rows_next_row(&walk, &row))
		count++;
	return (count);
}

static uint32_t
rows_in_page(const board_t *board, uint32_t page)
{
	smlm_rows_rows_fields_t states = { 0 };

	smlm_rows_read_rows(&board->pages[page], &states);
	return (states.count);
}

/* A row a minute: the first pages are small, and a cut costs few of the first rows. */
static void
test_minutes(smlm_unit_t *unit)
{
	static const uint32_t sizes[] = { 0, 1, 2, 4, 8, 16, 16, 0 };
	static const struct {
		uint32_t	minute;
		uint32_t	rows;
	} cuts[] = { { 2, 1 }, { 10, 7 }, { 60, 47 } };
	board_t *board = board_new(&climate);
	uint32_t cut = 0;

	for (uint32_t minute = 1; minute < 64; minute++) {
		run(board, minute * MINUTE);
		SMLM_CHECK_EQ(unit, add(board, (int32_t)minute), SMLM_ROWS_ADD_TAKEN);
		run(board, minute * MINUTE);
		if (cut < 3 && minute == cuts[cut].minute)
			SMLM_CHECK_EQ(unit, rows_written(board), cuts[cut++].rows);
		if (minute == 15) {
			/* A start's first fifteen rows are four pages, behind a head. */
			SMLM_CHECK_EQ(unit, board->counts.writes, 5);
			SMLM_CHECK_EQ(unit, board->counts.erases, 1);
		}
	}
	for (uint32_t i = 1; i < 7; i++)
		SMLM_CHECK_EQ(unit, rows_in_page(board, i), sizes[i]);
	free(board);
}

/* Rows that come while the first page waits for its unit's erase go into it. */
static void
test_rows_at_once(smlm_unit_t *unit)
{
	board_t *board = board_new(&climate);

	for (int32_t i = 0; i < 16; i++)
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_TAKEN);
	run(board, 0);
	SMLM_CHECK_EQ(unit, board->counts.erases, 1);
	SMLM_CHECK_EQ(unit, board->counts.writes, 2);
	SMLM_CHECK_EQ(unit, rows_in_page(board, 1), 16);
	free(board);
}

/* Two rows an hour apart are two writes, and the second waits as long as a row may. */
static void
test_slow_rows(smlm_unit_t *unit)
{
	board_t *board = board_new(&climate);
	smlm_range_op_t op;
	const uint64_t due = 2 * HOUR + 16 * MINUTE;

	run(board, HOUR);
	add(board, 1);
	run(board, 2 * HOUR);
	SMLM_CHECK_EQ(unit, rows_written(board), 1);
	add(board, 2);
	SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == due);
	op = smlm_rows_log_next(&board->log, due - 1);
	SMLM_CHECK_EQ(unit, op.work, SMLM_RANGE_NOTHING);
	run(board, due);
	SMLM_CHECK_EQ(unit, rows_written(board), 2);
	SMLM_CHECK_EQ(unit, board->counts.writes, 3);
	SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == SMLM_NEVER);
	free(board);
}

/* The oldest row of a page states its deadline, and no later row puts it off. */
static void
test_deadline(smlm_unit_t *unit)
{
	board_t *board = board_new(&climate);

	for (int32_t i = 0; i < 16; i++)
		add(board, i);
	for (uint64_t minute = 60; minute < 76; minute += 5) {
		run(board, minute * MINUTE);
		add(board, (int32_t)minute);
		SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == 76 * MINUTE);
	}
	run(board, 76 * MINUTE);
	SMLM_CHECK_EQ(unit, rows_in_page(board, 2), 4);
	free(board);
}

/*
 * A page that is full takes no row until its write has ended, and the next page says how
 * many were dropped: three before the write and one in it.
 */
static void
test_dropped(smlm_unit_t *unit)
{
	board_t *board = board_new(&climate);
	smlm_rows_walk_t walk;
	smlm_rows_row_t row;
	smlm_range_op_t op;

	for (int32_t i = 0; i < 16; i++)
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_TAKEN);
	for (int32_t i = 16; i < 19; i++)
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_WAITING);
	do {
		op = smlm_rows_log_next(&board->log, 0);
		if (op.work != SMLM_RANGE_WRITE || op.slot != 1)
			carry_out(board, &op);
	} while (op.work != SMLM_RANGE_WRITE || op.slot != 1);
	SMLM_CHECK_EQ(unit, add(board, 19), SMLM_ROWS_ADD_WAITING);
	SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == SMLM_NEVER);
	SMLM_CHECK_EQ(unit, smlm_rows_log_next(&board->log, HOUR).work,
	    SMLM_RANGE_NOTHING);
	carry_out(board, &op);

	for (int32_t i = 20; i < 36; i++)
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_TAKEN);
	run(board, 0);
	walk = fetch(board);
	for (int32_t i = 0; i < 36; i++) {
		if (i >= 16 && i < 20)
			continue;
		SMLM_CHECK(unit, smlm_rows_next_row(&walk, &row));
		SMLM_CHECK_EQ(unit, row.numbers[0], i);
		SMLM_CHECK(unit, row.missing == (i == 20 ? 4 : 0));
	}
	SMLM_CHECK(unit, !smlm_rows_next_row(&walk, &row));
	free(board);
}

/* A row that comes while the unit is erased, or its head written, joins the page. */
static void
test_rows_between(smlm_unit_t *unit)
{
	board_t *board = board_new(&climate);
	smlm_range_op_t op;

	run(board, 0);
	add(board, 0);
	for (int32_t i = 1; i < 3; i++) {
		op = smlm_rows_log_next(&board->log, 0);
		SMLM_CHECK_EQ(unit, op.work,
		    i == 1 ? SMLM_RANGE_ERASE : SMLM_RANGE_WRITE);
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_TAKEN);
		carry_out(board, &op);
	}
	run(board, 0);
	SMLM_CHECK_EQ(unit, rows_in_page(board, 1), 3);
	free(board);
}

/* The bytes of a head and of two pages, against ones that the tests write. */
static void
test_bytes(smlm_unit_t *unit)
{
	static const char *const names[] = {
		"rig", "all", "a", "b", "c", "d", "e", "f", "g", "h",
	};
	static const int32_t numbers[SMLM_ROWS_COLUMNS_MOST] = {
		INT32_MIN, -1, 0, 1, 255, 256, 65536, INT32_MAX,
	};
	board_t *board = board_new(&wide);
	smlm_rows_page_t page;

	board->now = 1234567;
	SMLM_CHECK_EQ(unit, smlm_rows_log_add(&board->log, numbers, board->now),
	    SMLM_ROWS_ADD_TAKEN);
	run(board, board->now);
	rows_bytes_head(&page, 1, names, 10);
	SMLM_CHECK_EQ(unit, memcmp(&page, &board->pages[0], sizeof(page)), 0);
	rows_bytes_begin(&page, 8, 0, 1234);
	rows_bytes_add(&page, 0, numbers);
	SMLM_CHECK_EQ(unit, memcmp(&page, &board->pages[1], sizeof(page)), 0);

	/* A full page of eight columns is six rows, and the next row finds no room. */
	rows_bytes_begin(&page, 8, 1, 2000);
	for (uint32_t i = 0; i < 6; i++) {
		board->now = 2000000 + i * 1999;
		SMLM_CHECK_EQ(unit, smlm_rows_log_add(&board->log, numbers,
		    board->now), SMLM_ROWS_ADD_TAKEN);
		rows_bytes_add(&page, i * 1999 / 1000, numbers);
	}
	SMLM_CHECK_EQ(unit, add(board, 0), SMLM_ROWS_ADD_WAITING);
	run(board, board->now);
	SMLM_CHECK_EQ(unit, memcmp(&page, &board->pages[2], sizeof(page)), 0);
	free(board);
}

/*
 * A hundred rows a second until the range is full.  Each row of a start's 15 first is in
 * one of four pages, every other page is full, and a unit costs an erase and 16 writes.
 */
static void
test_full(smlm_unit_t *unit)
{
	const uint32_t most = UNITS * (PAGES - 1) * 16 - (4 * 16 - 15);
	board_t *board = board_new(&climate);
	smlm_rows_walk_t walk;
	smlm_rows_row_t row;
	uint32_t taken = 0;

	while (add(board, (int32_t)taken) == SMLM_ROWS_ADD_TAKEN) {
		taken++;
		run(board, board->now + HZ / 100);
	}
	SMLM_CHECK_EQ(unit, taken, most);
	SMLM_CHECK_EQ(unit, board->log.state, SMLM_ROWS_FULL);
	SMLM_CHECK_EQ(unit, add(board, 0), SMLM_ROWS_ADD_FULL);
	SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == SMLM_NEVER);
	SMLM_CHECK_EQ(unit, board->counts.erases, UNITS);
	SMLM_CHECK_EQ(unit, board->counts.writes, UNITS * PAGES);

	walk = fetch(board);
	for (uint32_t i = 0; i < taken; i++) {
		SMLM_CHECK(unit, smlm_rows_next_row(&walk, &row));
		SMLM_CHECK_EQ(unit, row.numbers[1], (int32_t)i);
		SMLM_CHECK(unit, row.ms == i * 10);
		SMLM_CHECK(unit, row.missing == 0);
		SMLM_CHECK_EQ(unit, row.start, 1);
	}
	SMLM_CHECK(unit, !smlm_rows_next_row(&walk, &row));

	/* The next start takes rows until it has read the last page, and writes none. */
	start_again(board, &climate);
	SMLM_CHECK_EQ(unit, add(board, 0), SMLM_ROWS_ADD_TAKEN);
	run(board, HOUR);
	SMLM_CHECK_EQ(unit, board->counts.reads, 1);
	SMLM_CHECK_EQ(unit, board->counts.erases + board->counts.writes, 0);
	SMLM_CHECK_EQ(unit, add(board, 0), SMLM_ROWS_ADD_FULL);
	free(board);
}

/* A start without a row costs its pass, and takes no unit. */
static void
test_no_row(smlm_unit_t *unit)
{
	board_t *board = board_new(&climate);

	run(board, 24 * HOUR);
	SMLM_CHECK_EQ(unit, board->counts.reads, UNITS * PAGES);
	SMLM_CHECK_EQ(unit, board->counts.erases + board->counts.writes, 0);
	SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == SMLM_NEVER);
	free(board);
}

/* Any operation that is refused ends the writing, and the next start writes again. */
static void
test_refused(smlm_unit_t *unit)
{
	static const smlm_range_work_t works[] = {
		SMLM_RANGE_READ, SMLM_RANGE_ERASE, SMLM_RANGE_WRITE,
	};

	for (uint32_t i = 0; i < sizeof(works) / sizeof(works[0]); i++) {
		board_t *board = board_new(&climate);

		board->refuses = works[i];
		add(board, 1);
		run(board, HOUR);
		SMLM_CHECK_EQ(unit, board->log.state, SMLM_ROWS_FAILED);
		SMLM_CHECK_EQ(unit, add(board, 2), SMLM_ROWS_ADD_FAILED);
		SMLM_CHECK(unit, smlm_rows_log_wake(&board->log) == SMLM_NEVER);
		SMLM_CHECK_EQ(unit, rows_written(board), 0);

		board->refuses = SMLM_RANGE_NOTHING;
		start_again(board, &climate);
		SMLM_CHECK_EQ(unit, add(board, 3), SMLM_ROWS_ADD_TAKEN);
		run(board, HOUR);
		SMLM_CHECK_EQ(unit, rows_written(board), 1);
		free(board);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_minutes),
	SMLM_UNIT_CASE(test_rows_at_once),
	SMLM_UNIT_CASE(test_slow_rows),
	SMLM_UNIT_CASE(test_deadline),
	SMLM_UNIT_CASE(test_dropped),
	SMLM_UNIT_CASE(test_rows_between),
	SMLM_UNIT_CASE(test_bytes),
	SMLM_UNIT_CASE(test_full),
	SMLM_UNIT_CASE(test_no_row),
	SMLM_UNIT_CASE(test_refused),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
