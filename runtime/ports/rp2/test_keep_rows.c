/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store's operations and the log's in the passes of one loop (keep_rows.c), over a
 * flash that is memory (flash_model.h) and takes its longest for each: a start whose
 * values are read before the program runs, a save and a page that are due together, and
 * rows until their range is full, beside a value that is saved all the while.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flash.h"
#include "keep.h"
#include "keep_rows.h"
#include "rows.h"
#include "rp2.h"
#include "smlmicro.h"

#define	NAME(name)	{ (const uint8_t *)(name), sizeof(name) - 1 }

enum {
	UNITS = SMLM_RP2_FLASH_ROWS_UNITS,
	PAGES = SMLM_ROWS_UNIT_PAGES,
	/* A start's pages have 1, 2, 4, 8 and then sixteen rows, of fifteen to a unit. */
	ROWS = 1 + 2 + 4 + 8 + 16 * (UNITS * (PAGES - 1) - 4),
};

static const smlm_rows_head_t table = {
	.project = NAME("test"),
	.table = NAME("passes"),
	.columns = { NAME("number") },
	.column_count = 1,
};

/* A board whose program keeps one number and adds rows. */
typedef struct board {
	smlm_store_devices_t	kept;
	smlm_store_value_t	value;
	uint8_t			bytes[SMLM_STORE_NUMBER_BYTES];
	smlm_rows_log_t		log;
	smlm_rp2_keep_rows_t	both;
} board_t;

/* The program: what its next run sets and adds. */
static struct {
	board_t		*board;
	uint32_t	 runs;
	uint8_t		 sets;		/* or 0 */
	uint32_t	 adds;		/* rows */
	int32_t		 number;	/* of the next row */
} program;

/* A start without the power's having gone: the flash and its clock are as they were. */
static void
start(board_t *board)
{
	*board = (board_t){ .value = { .key = 7, .bytes = board->bytes,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER,
	    .most = SMLM_STORE_NUMBER_BYTES,
	    .length = SMLM_STORE_NUMBER_BYTES } };
	smlm_store_begin(&board->kept.store, &board->value, 1,
	    SMLM_RP2_TICK_HZ, SMLM_STORE_RP2040_PACE_MS);
	smlm_rp2_keep_start(&board->kept);
	smlm_rows_log_begin(&board->log, &table, UNITS, SMLM_RP2_TICK_HZ);
	smlm_rp2_keep_rows_begin(&board->both, &board->kept, &board->log);
	program.board = board;
}

/* The engine, in whose place the program stands. */
smlm_result_t
smlm_run(smlm_engine_t *, uint32_t, uint64_t)
{
	board_t *const board = program.board;
	const uint8_t bytes[SMLM_STORE_NUMBER_BYTES] = { program.sets };

	need(!flash_model.masked, "the engine runs with the interrupts masked");
	need(board->kept.store.state != SMLM_STORE_READING,
	    "the program runs before its value is read");
	if (program.sets != 0)
		need(smlm_store_change(&board->kept.store, 0, bytes,
		    sizeof(bytes), board->kept.now) == SMLM_STORE_SET_CHANGED,
		    "a value does not take what is set");
	for (; program.adds > 0; program.adds--)
		need(smlm_rows_log_add(&board->log, &program.number,
		    flash_model.now) == SMLM_ROWS_ADD_TAKEN &&
		    program.number++ >= 0, "a row is not taken");
	program.sets = 0;
	program.runs++;
	return ((smlm_result_t){ .wake = SMLM_NEVER });
}

/* A pass of the loop, and the instant until which the loop may sleep. */
static uint64_t
pass(board_t *board)
{
	const uint32_t sent = flash_model.sent, reads = flash_model.reads;
	const uint32_t runs = program.runs;
	uint64_t wake;

	smlm_rp2_feed();
	wake = smlm_rp2_keep_rows_run(&board->both, NULL, 1).wake;
	need(flash_model.sent - sent <= 1, "a pass takes two operations");
	need(flash_model.reads - reads <= 1, "a pass takes two reads");
	need(program.runs - runs == 1, "a pass is not one run of the engine");
	return (wake);
}

/* Passes until nothing is owed, each at the instant for which the loop wakes. */
static void
settle(board_t *board)
{
	uint64_t wake;

	while ((wake = pass(board)) != SMLM_NEVER)
		if (wake > flash_model.now)
			flash_model.now = wake;
}

/* The start's read of the rows' range goes on behind the program's first run. */
static void
check_a_start(board_t *board)
{
	flash_model.sent = flash_model.reads = program.runs = 0;
	start(board);
	need(flash_model.reads == SMLM_RP2_FLASH_STORE_UNITS * PAGES,
	    "a start reads more than its values before the program runs");
	settle(board);
	need(board->log.state == SMLM_ROWS_WRITING, "an erased range is not read");
	need(flash_model.sent == 0, "a start writes");
	need(program.runs == UNITS * PAGES,
	    "the read of the rows' range is not one page to a pass");
}

/*
 * A save and a page that become due together are an erase, a head and two writes, in
 * five passes, for each of which the watchdog is fed; and a program without a table has
 * the store's operations alone.
 */
static void
check_both(board_t *board)
{
	uint32_t before = flash_model.sent;

	program.sets = 1;
	(void)pass(board);
	flash_model.now = smlm_store_wake(&board->kept.store);
	program.adds = 1;
	settle(board);
	need(flash_model.sent - before == 5,
	    "a first save and a first page are not five operations");
	need(board->kept.store.state == SMLM_STORE_SAVING &&
	    board->log.state == SMLM_ROWS_WRITING, "an operation has failed");

	smlm_rp2_keep_rows_begin(&board->both, &board->kept, NULL);
	before = flash_model.sent;
	program.sets = 2;
	settle(board);
	need(flash_model.sent - before == 1, "a save alone is not one write");
	smlm_rp2_keep_rows_begin(&board->both, &board->kept, &board->log);
}

/* Rows until the range is full, each added once nothing of the log's is due. */
static void
check_full(board_t *board)
{
	static smlm_rows_page_t pages[UNITS * PAGES];
	const smlm_rows_range_t range = { .pages = pages, .units = UNITS };
	smlm_rows_walk_t walk;
	smlm_rows_row_t row;
	int32_t count = 0;

	while (board->log.state == SMLM_ROWS_WRITING) {
		program.adds = smlm_rows_log_wake(&board->log) != 0;
		if (program.adds != 0 && program.number % 4000 == 0)
			program.sets = (uint8_t)(3 + program.number / 4000);
		(void)pass(board);
	}
	need(board->log.state == SMLM_ROWS_FULL && program.number == ROWS,
	    "the range does not take the rows that it has room for");
	settle(board);

	for (uint32_t unit = 0; unit < UNITS; unit++)
		need(smlm_rp2_flash_read(SMLM_RP2_FLASH_ROWS, unit, 0,
		    (smlm_rp2_page_t *)&pages[unit * PAGES], PAGES),
		    "a unit of the range is not read");
	walk = smlm_rows_walk(&range);
	need(smlm_rows_next_table(&walk), "the range names no table");
	for (; smlm_rows_next_row(&walk, &row); count++)
		need(row.start == 1 && row.missing == 0 && row.numbers[0] == count,
		    "a row is not read in its place");
	need(count == ROWS && !smlm_rows_next_table(&walk) &&
	    smlm_rows_passed_over(&range) == 0, "a page is not read");

	start(board);
	settle(board);
	need(board->log.state == SMLM_ROWS_FULL, "a full range is not seen");
	need(board->bytes[0] == 3 + (ROWS - 1) / 4000,
	    "the value is not the one that was set last");
	flash_model_need_rest_untouched();
}

/* An operation that the flash refuses ends the log and not the store. */
static void
check_failure(board_t *board)
{
	for (uint32_t unit = 0; unit < UNITS; unit++)
		need(smlm_rp2_flash_erase(SMLM_RP2_FLASH_ROWS, unit).end ==
		    SMLM_RP2_FLASH_DONE, "an erase did not end");
	start(board);
	settle(board);
	program.adds = 1;
	(void)pass(board);
	flash_model.sticks = 0x01;
	settle(board);
	flash_model.sticks = 0;
	need(board->log.state == SMLM_ROWS_FAILED,
	    "a write that reads back otherwise passes for done");
	program.sets = 200;
	settle(board);
	start(board);
	need(board->bytes[0] == 200, "the store ends with the log");
}

int
main(void)
{
	static board_t board;

	flash_model_begin();
	for (uint32_t i = 0; i < SMLM_RP2_FLASH_STORE_UNITS; i++)
		need(smlm_rp2_flash_erase(SMLM_RP2_FLASH_STORE, i).end ==
		    SMLM_RP2_FLASH_DONE, "an erase did not end");
	for (uint32_t i = 0; i < UNITS; i++)
		need(smlm_rp2_flash_erase(SMLM_RP2_FLASH_ROWS, i).end ==
		    SMLM_RP2_FLASH_DONE, "an erase did not end");
	check_a_start(&board);
	check_both(&board);
	check_full(&board);
	check_failure(&board);
	return (0);
}
