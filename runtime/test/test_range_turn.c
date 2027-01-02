/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store and the log of rows in turn, in logical time over a Pico's two ranges, in the
 * passes of a loop that sleeps until the instant it is told: in which order their operations
 * come, when each begins while an erase takes its longest, and what either does without the
 * other.
 */

#include <stdlib.h>
#include <string.h>

#include "range_turn.h"
#include "smlm_slot.h"
#include "smlmicro.h"
#include "unit.h"

#define	NAME(name)	{ (const uint8_t *)(name), sizeof(name) - 1 }

/* The clock has a tick for each millisecond. */
enum {
	HZ = 1000,
	MINUTE = 60 * HZ,
	HOUR = 60 * MINUTE,
	ROWS_UNITS = SMLM_SLOT_RP2040_ROWS_UNITS,
	PAGES = SMLM_ROWS_UNIT_PAGES,
	RANGES = 2,
	/* The longest that the flash's sheet gives each operation. */
	ERASE_MS = 400,
	WRITE_MS = 3,
};

static_assert(SMLM_STORE_SLOTS == PAGES && SMLM_STORE_UNITS <= ROWS_UNITS);

static const smlm_rows_head_t lamp = {
	.project = NAME("logger"),
	.table = NAME("lamp"),
	.columns = { NAME("on") },
	.column_count = 1,
};

/* An operation that was carried out: E, W or R of the store's range, e, w or r of the rows'. */
typedef struct event {
	char		work;
	uint64_t	at;	/* when it began */
} event_t;

typedef struct board {
	smlm_kept_page_t	pages[RANGES][ROWS_UNITS * PAGES];
	smlm_store_t		store;
	smlm_store_value_t	value;
	uint8_t			bytes[SMLM_STORE_NUMBER_BYTES];
	smlm_rows_log_t		log;
	smlm_range_turn_t	turn;
	uint64_t		now;
	event_t			events[2 * ROWS_UNITS * PAGES];
	uint32_t		count;		/* of events */
	char			refuses;	/* as an event's work */
} board_t;

/* A start that has read its ranges, of a program that keeps a number, adds rows, or both. */
static board_t *
board_new(bool keeps, bool adds)
{
	board_t *board = calloc(1, sizeof(*board));

	if (board == NULL)
		abort();
	memset(board->pages, SMLM_ROWS_FILL_BYTE, sizeof(board->pages));
	board->value = (smlm_store_value_t){
		.key = 1,
		.bytes = board->bytes,
		.kind = SMLM_STORE_VALUE_KIND_NUMBER,
		.most = SMLM_STORE_NUMBER_BYTES,
		.length = SMLM_STORE_NUMBER_BYTES,
	};
	smlm_store_begin(&board->store, &board->value, 1, HZ,
	    SMLM_STORE_RP2040_PACE_MS);
	smlm_rows_log_begin(&board->log, &lamp, ROWS_UNITS, HZ);
	board->turn = (smlm_range_turn_t){
		.store = keeps ? &board->store : NULL,
		.rows = adds ? &board->log : NULL,
	};
	return (board);
}

/* Carries out an operation, and the clock goes on by what it takes. */
static void
carry_out(board_t *board, const smlm_range_turn_op_t *next)
{
	const smlm_range_op_t *op = &next->op;
	static const char works[RANGES][SMLM_RANGE_WRITE + 1] = {
		[SMLM_RANGE_OWNER_STORE] = { '-', 'R', 'E', 'W' },
		[SMLM_RANGE_OWNER_ROWS] = { '-', 'r', 'e', 'w' },
	};
	smlm_kept_page_t *page = &board->pages[next->owner][op->unit * PAGES +
	    op->slot];
	const char work = works[next->owner][op->work];
	const bool succeeds = work != board->refuses;

	if (board->count == sizeof(board->events) / sizeof(board->events[0]))
		abort();
	board->events[board->count++] = (event_t){ work, board->now };
	if (op->work == SMLM_RANGE_READ) {
		memcpy(op->to, page, sizeof(*page));
	} else if (op->work == SMLM_RANGE_ERASE) {
		board->now += ERASE_MS;
		if (succeeds)
			memset(page, SMLM_ROWS_FILL_BYTE, PAGES * sizeof(*page));
	} else {
		board->now += WRITE_MS;
		if (succeeds)
			memcpy(page, op->from, sizeof(*page));
	}
	smlm_range_turn_ended(&board->turn, succeeds);
}

/* One pass of the loop, which carries out one operation at the most. */
static void
pass(board_t *board)
{
	const smlm_range_turn_op_t next = smlm_range_turn_next(&board->turn,
	    board->now);

	if (next.op.work != SMLM_RANGE_NOTHING)
		carry_out(board, &next);
}

/* The program sleeps until until, and the loop wakes for the operations alone. */
static void
run(board_t *board, uint64_t until)
{
	uint64_t wake;

	while ((wake = smlm_range_turn_wake(&board->turn)) <= until) {
		if (wake > board->now)
			board->now = wake;
		pass(board);
	}
	if (until > board->now)
		board->now = until;
}

/* The same board a minute behind its start's reads, which are then forgotten. */
static board_t *
board_started(bool keeps, bool adds)
{
	board_t *board = board_new(keeps, adds);

	run(board, MINUTE);
	board->count = 0;
	return (board);
}

static void
set(board_t *board, uint8_t number)
{
	const uint8_t bytes[SMLM_STORE_NUMBER_BYTES] = { number };

	smlm_store_change(&board->store, 0, bytes, sizeof(bytes), board->now);
}

static smlm_rows_add_t
add(board_t *board, int32_t number)
{
	return (smlm_rows_log_add(&board->log, &number, board->now));
}

/* Whether the operations so far are these, in this order. */
static bool
went(const board_t *board, const char *works)
{
	if (strlen(works) != board->count)
		return (false);
	for (uint32_t i = 0; i < board->count; i++)
		if (board->events[i].work != works[i])
			return (false);
	return (true);
}

static uint32_t
rows_in_page(const board_t *board, uint32_t page)
{
	smlm_rows_rows_fields_t states = { 0 };

	smlm_rows_read_rows(&board->pages[SMLM_RANGE_OWNER_ROWS][page], &states);
	return (states.count);
}

/* A start reads both ranges, a page of either in turn while both have one. */
static void
test_start_reads_in_turn(smlm_unit_t *unit)
{
	const uint32_t slots = SMLM_STORE_UNITS * SMLM_STORE_SLOTS;
	board_t *board = board_new(true, true);

	while (board->store.state == SMLM_STORE_READING)
		pass(board);
	SMLM_CHECK(unit, board->count <= 2 * slots);
	for (uint32_t i = 2; i < board->count; i++)
		SMLM_CHECK(unit, board->events[i].work != board->events[i - 1].work);
	run(board, 0);
	SMLM_CHECK_EQ(unit, board->count, slots + ROWS_UNITS * PAGES);
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == SMLM_NEVER);
	free(board);
}

/* The loop wakes for the earlier of a page's deadline and a save, whichever that is. */
static void
test_wakes_for_both(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);
	uint64_t due;

	add(board, 1);
	run(board, HOUR);
	SMLM_CHECK(unit, went(board, "eww"));
	due = board->now + SMLM_ROWS_WAIT_MS;
	add(board, 2);
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == due);

	set(board, 1);
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) ==
	    HOUR + SMLM_STORE_REST_MS);
	run(board, due - 1);
	SMLM_CHECK(unit, went(board, "ewwEW"));
	set(board, 2);
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == due);
	run(board, 2 * HOUR);
	SMLM_CHECK(unit, went(board, "ewwEWwW"));
	SMLM_CHECK(unit, board->events[5].at == due);
	SMLM_CHECK(unit, board->events[6].at == due - 1 + SMLM_STORE_REST_MS);
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == SMLM_NEVER);
	free(board);
}

/* A store's erase begins just before a page's deadline: the page is next, and then the save. */
static void
test_erase_at_a_deadline(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);
	uint64_t due;

	add(board, 1);
	run(board, HOUR);
	due = board->now + SMLM_ROWS_WAIT_MS;
	add(board, 2);
	run(board, due - 1 - SMLM_STORE_REST_MS);
	set(board, 1);
	board->count = 0;
	run(board, 2 * HOUR);
	SMLM_CHECK(unit, went(board, "EwW"));
	SMLM_CHECK(unit, board->events[0].at == due - 1);
	SMLM_CHECK(unit, board->events[1].at == due - 1 + ERASE_MS);
	SMLM_CHECK_EQ(unit, rows_in_page(board, 2), 1);
	free(board);
}

/* A rows' erase begins just before a save is due, which waits for no more than it. */
static void
test_erase_at_a_save(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);
	const uint64_t due = board->now + SMLM_STORE_REST_MS;

	set(board, 1);
	run(board, due - 1);
	add(board, 1);
	run(board, HOUR);
	SMLM_CHECK(unit, went(board, "eEwWw"));
	SMLM_CHECK(unit, board->events[0].at == due - 1);
	SMLM_CHECK(unit, board->events[1].at == due - 1 + ERASE_MS);
	free(board);
}

/*
 * A page that opens a unit waits at the longest for three operations of the store's: the
 * write that began just before it, which filled a unit, then the erase and the write of the
 * next save.
 */
static void
test_longest_wait(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);
	smlm_range_turn_op_t next;
	uint64_t due;

	for (uint8_t i = 1; i < SMLM_STORE_SLOTS; i++) {
		set(board, i);
		run(board, board->now + HOUR);
	}
	set(board, 100);
	board->now += SMLM_STORE_REST_MS;
	board->count = 0;
	next = smlm_range_turn_next(&board->turn, board->now);
	due = board->now;
	add(board, 1);
	set(board, 101);
	carry_out(board, &next);
	run(board, board->now + HOUR);
	SMLM_CHECK(unit, went(board, "WeEwWw"));
	SMLM_CHECK(unit, board->events[5].at - due == 2 * ERASE_MS + 3 * WRITE_MS);
	SMLM_CHECK(unit, board->events[5].at - due < 2 * HZ);
	free(board);
}

/* While an operation is out nobody has another, and nothing is waited for. */
static void
test_one_is_out(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);
	smlm_range_turn_op_t next;

	set(board, 1);
	board->now += SMLM_STORE_REST_MS;
	add(board, 1);
	for (uint32_t i = 0; i < 5; i++) {
		next = smlm_range_turn_next(&board->turn, board->now);
		SMLM_CHECK(unit, next.op.work != SMLM_RANGE_NOTHING);
		SMLM_CHECK_EQ(unit, smlm_range_turn_next(&board->turn,
		    board->now).op.work, SMLM_RANGE_NOTHING);
		SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == SMLM_NEVER);
		carry_out(board, &next);
	}
	SMLM_CHECK(unit, went(board, "EeWww"));
	free(board);
}

/* A write that fails ends its own side's writing, and the other goes on. */
static void
test_failed_write(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);

	board->refuses = 'w';
	set(board, 1);
	run(board, board->now + SMLM_STORE_REST_MS - 1);
	add(board, 1);
	run(board, HOUR);
	SMLM_CHECK(unit, went(board, "eEwW"));
	SMLM_CHECK_EQ(unit, board->log.state, SMLM_ROWS_FAILED);
	SMLM_CHECK_EQ(unit, add(board, 2), SMLM_ROWS_ADD_FAILED);
	set(board, 2);
	run(board, 2 * HOUR);
	SMLM_CHECK(unit, went(board, "eEwWW"));
	SMLM_CHECK_EQ(unit, board->store.state, SMLM_STORE_SAVING);
	free(board);

	board = board_started(true, true);
	board->refuses = 'W';
	set(board, 1);
	run(board, HOUR);
	SMLM_CHECK_EQ(unit, board->store.state, SMLM_STORE_ENDED);
	set(board, 2);
	add(board, 1);
	run(board, 2 * HOUR);
	SMLM_CHECK(unit, went(board, "EWeww"));
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == SMLM_NEVER);
	free(board);
}

/* Rows that come just too slowly to fill a page are written fifteen at a time. */
static void
test_just_too_slow(smlm_unit_t *unit)
{
	board_t *board = board_started(false, true);

	for (int32_t i = 0; i < 16; i++)
		add(board, i);
	run(board, HOUR);
	board->count = 0;
	for (int32_t i = 0; i < 60; i++) {
		run(board, HOUR + (uint64_t)i * (64 * HZ + 1));
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_TAKEN);
	}
	run(board, 3 * HOUR);
	SMLM_CHECK(unit, went(board, "wwww"));
	for (uint32_t page = 2; page < 6; page++)
		SMLM_CHECK_EQ(unit, rows_in_page(board, page), 15);
	free(board);
}

/* A log's RAM is two pages and its account of them. */
static void
test_memory(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, sizeof(smlm_rows_log_t) <= 2 * SMLM_ROWS_PAGE_BYTES + 128);
}

/* A row that comes at a full page behind a save is dropped, and the next page counts it. */
static void
test_full_page_behind_a_save(smlm_unit_t *unit)
{
	board_t *board = board_started(true, true);
	smlm_rows_rows_fields_t states;

	add(board, 0);
	run(board, HOUR);
	set(board, 1);
	run(board, HOUR + SMLM_STORE_REST_MS - 1);
	board->now++;
	pass(board);
	for (int32_t i = 1; i < 17; i++)
		SMLM_CHECK_EQ(unit, add(board, i), SMLM_ROWS_ADD_TAKEN);
	SMLM_CHECK_EQ(unit, add(board, 17), SMLM_ROWS_ADD_WAITING);
	run(board, board->now);
	SMLM_CHECK_EQ(unit, add(board, 18), SMLM_ROWS_ADD_TAKEN);
	run(board, 2 * HOUR);
	SMLM_CHECK(unit, went(board, "ewwEwWw"));
	SMLM_CHECK_EQ(unit, rows_in_page(board, 2), 16);
	SMLM_CHECK(unit, smlm_rows_read_rows(
	    &board->pages[SMLM_RANGE_OWNER_ROWS][3], &states));
	SMLM_CHECK_EQ(unit, states.before, 18);
	free(board);
}

/* A program with one of the two has its operations, and none of the other's. */
static void
test_alone(smlm_unit_t *unit)
{
	board_t *board = board_new(true, false);

	run(board, MINUTE);
	SMLM_CHECK_EQ(unit, board->count, SMLM_STORE_UNITS * SMLM_STORE_SLOTS);
	board->count = 0;
	set(board, 1);
	run(board, HOUR);
	SMLM_CHECK(unit, went(board, "EW"));
	free(board);

	board = board_new(false, true);
	run(board, MINUTE);
	SMLM_CHECK_EQ(unit, board->count, ROWS_UNITS * PAGES);
	board->count = 0;
	add(board, 1);
	run(board, HOUR);
	SMLM_CHECK(unit, went(board, "eww"));
	free(board);

	board = board_new(false, false);
	run(board, HOUR);
	SMLM_CHECK_EQ(unit, board->count, 0);
	SMLM_CHECK(unit, smlm_range_turn_wake(&board->turn) == SMLM_NEVER);
	free(board);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_start_reads_in_turn),
	SMLM_UNIT_CASE(test_wakes_for_both),
	SMLM_UNIT_CASE(test_erase_at_a_deadline),
	SMLM_UNIT_CASE(test_erase_at_a_save),
	SMLM_UNIT_CASE(test_longest_wait),
	SMLM_UNIT_CASE(test_one_is_out),
	SMLM_UNIT_CASE(test_failed_write),
	SMLM_UNIT_CASE(test_just_too_slow),
	SMLM_UNIT_CASE(test_memory),
	SMLM_UNIT_CASE(test_full_page_behind_a_save),
	SMLM_UNIT_CASE(test_alone),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
