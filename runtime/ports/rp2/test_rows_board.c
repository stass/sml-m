/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The log's operations beside the store's between the runs of a program, on a board
 * (keep_rows.h): the range is erased, and then the firmware adds numbered rows until it is
 * full, while a value of the firmware's own is set now and then.  The program is the strip
 * of test_keep_program.h, which knows nothing of rows.  Nothing has to be wired, and what the two
 * ranges held before is lost.
 *
 * A row is its number, from 0, and the microseconds for which the longest operation since
 * the row before kept every handler off: so the range, which tools/board/rp2040_rows.rb
 * reads through the chip's loader, holds the pause of every erase.  The firmware says how
 * many rows there are, how long a start's read of the empty range and of the full one
 * takes, and the longest pauses.
 */

#include <stdint.h>
#include <string.h>

#include "flash.h"
#include "test_keep_program.h"
#include "keep_rows.h"
#include "rp2.h"
#include "unit_turn.h"

enum {
	STARTED = 1,
	ENDED = 2,
	GRANT = 2000,
	/* The rows from one setting of the value to the next: fewer saves than a start has. */
	ROWS_TO_A_VALUE = 4000,
	/* A write keeps the handlers off for less, and an erase for more. */
	AN_ERASE_US = 10000,
};

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

#define	NAME(name)	{ (const uint8_t *)(name), sizeof(name) - 1 }

static const smlm_rows_head_t table = {
	.project = NAME("board"),
	.table = NAME("pauses"),
	.columns = { NAME("number"), NAME("held_us") },
	.column_count = 2,
};

static smlm_rows_log_t rows;
static smlm_rp2_keep_rows_t both;
static smlm_store_value_t value;
static uint8_t bytes[SMLM_STORE_NUMBER_BYTES];

static uint32_t longest_erase, longest_write;
static uint32_t settings;	/* of the value */

/* The value as the store's range has it; the log is left unread. */
static void
start(void)
{
	memset(bytes, 0, sizeof(bytes));
	value = (smlm_store_value_t){ .key = 1, .bytes = bytes,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER,
	    .most = SMLM_STORE_NUMBER_BYTES,
	    .length = SMLM_STORE_NUMBER_BYTES };
	smlm_store_begin(&smlm_rp2_kept.store, &value, 1, SMLM_RP2_TICK_HZ,
	    SMLM_STORE_RP2040_PACE_MS);
	smlm_rp2_keep_start(&smlm_rp2_kept);
	smlm_rows_log_begin(&rows, &table, SMLM_RP2_FLASH_ROWS_UNITS,
	    SMLM_RP2_TICK_HZ);
	smlm_rp2_keep_rows_begin(&both, &smlm_rp2_kept, &rows);
}

/* A pass of the loop, which never sleeps; for how long its operation held the handlers off. */
static uint32_t
pass(smlm_engine_t *engine)
{
	const uint64_t held = smlm_rp2_held_us;
	uint32_t held_us;

	smlm_rp2_feed();
	smlm_rp2_doorbell_clear();
	(void)smlm_rp2_keep_rows_run(&both, engine, GRANT);
	held_us = (uint32_t)(smlm_rp2_held_us - held);
	if (held_us > AN_ERASE_US)
		longest_erase = greater(longest_erase, held_us);
	else
		longest_write = greater(longest_write, held_us);
	return (held_us);
}

/* Passes until the start has read the rows' range; how long that took. */
static uint32_t
read_the_range(smlm_engine_t *engine)
{
	const uint64_t from = smlm_rp2_now_us();

	while (rows.state == SMLM_ROWS_READING)
		(void)pass(engine);
	return ((uint32_t)(smlm_rp2_now_us() - from));
}

static bool
erase_the_range(void)
{
	for (uint32_t unit = SMLM_RP2_FLASH_ROWS_UNITS; unit-- > 0;)
		if (smlm_rp2_flash_erase(SMLM_RP2_FLASH_ROWS, unit).end !=
		    SMLM_RP2_FLASH_DONE)
			return (false);
	return (true);
}

/* Another value, which the store owes from now on. */
static void
set_value(void)
{
	uint8_t number[SMLM_STORE_NUMBER_BYTES];

	memcpy(number, bytes, sizeof(number));
	number[0]++;
	smlm_store_change(&smlm_rp2_kept.store, 0, number, sizeof(number),
	    smlm_rp2_now_us());
	settings++;
}

/* Adds rows, each when the log owes no operation, until the range is full; their count. */
static uint32_t
fill_the_range(smlm_engine_t *engine)
{
	int32_t row[] = { 0, 0 };	/* as the table's columns */

	while (rows.state == SMLM_ROWS_WRITING) {
		if (smlm_rows_log_wake(&rows) != 0 && smlm_rows_log_add(&rows,
		    row, smlm_rp2_now_us()) == SMLM_ROWS_ADD_TAKEN) {
			if (row[0]++ % ROWS_TO_A_VALUE == 0)
				set_value();
			row[1] = 0;
		}
		row[1] = (int32_t)greater((uint32_t)row[1], pass(engine));
	}
	while (smlm_range_turn_wake(&both.turn) != SMLM_NEVER)
		(void)pass(engine);
	return ((uint32_t)row[0]);
}

static const char *
run(void)
{
	smlm_engine_t *const engine = engine_of_the_program();
	const char *wrong;
	uint8_t last;

	if (engine == NULL)
		return ("no engine");
	if (!erase_the_range())
		return ("an erase did not end");
	start();
	say("a start reads the empty range, us", read_the_range(engine));
	if (rows.state != SMLM_ROWS_WRITING)
		return ("the erased range does not read as empty");
	say("rows", fill_the_range(engine));
	if (rows.state != SMLM_ROWS_FULL)
		return ("an operation of the log has failed");
	if (smlm_rp2_kept.store.state != SMLM_STORE_SAVING)
		return ("an operation of the store has failed");
	wrong = fault_of_the_program(engine);
	if (wrong != NULL)
		return (wrong);

	last = bytes[0];
	start();
	if (bytes[0] != last)
		return ("a start does not read the last value");
	say("a start reads the full range, us", read_the_range(engine));
	if (rows.state != SMLM_ROWS_FULL)
		return ("the full range does not read as full");
	say("the value was set, times", settings);
	say("longest erase, us", longest_erase);
	say("longest write, us", longest_write);
	return (NULL);
}

void
smlm_rp2_main(void)
{
	const char *wrong;

	smlm_rp2_console_init();
	smlm_rp2_run_begin(SMLM_RP2_BUILD);
	smlm_rp2_progress(STARTED);
	wrong = run();
	if (wrong != NULL)
		smlm_rp2_run_out(wrong);
	smlm_rp2_run_end(wrong == NULL ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED, 0);
	smlm_rp2_progress(ENDED);
}
