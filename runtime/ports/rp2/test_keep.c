/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store's operations in the passes of a loop (keep.c), over a flash that is memory
 * (flash_model.h) and takes its longest for each: what a start, a first save, the saves
 * that fill a unit and the change to the next one do to the flash, and for how long they
 * keep every handler off.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "drivers.h"
#include "flash.h"
#include "keep.h"
#include "pins.h"
#include "rp2.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "unit_turn.h"

enum {
	REST_US = 1000 * SMLM_STORE_REST_MS,
	A_SECOND = SMLM_RP2_TICK_HZ,
};

/* A board whose program keeps one number, or none. */
typedef struct board {
	smlm_store_devices_t	kept;
	smlm_store_value_t	value;
	uint8_t			bytes[SMLM_STORE_NUMBER_BYTES];
} board_t;

static void
start(board_t *board, uint32_t values)
{
	*board = (board_t){ .value = { .key = 7, .bytes = board->bytes,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER,
	    .most = SMLM_STORE_NUMBER_BYTES,
	    .length = SMLM_STORE_NUMBER_BYTES } };
	smlm_store_begin(&board->kept.store, &board->value, values,
	    SMLM_RP2_TICK_HZ, SMLM_STORE_RP2040_PACE_MS);
	smlm_rp2_keep_start(&board->kept);
}

/* The program: what its next run sets, if anything, and when it has more to do. */
static struct {
	board_t		*board;
	uint32_t	 runs;
	uint8_t		 sets;		/* or 0 */
	uint64_t	 wake;
} program = { .wake = SMLM_NEVER };

/* The engine, in whose place the program stands. */
smlm_result_t
smlm_run(smlm_engine_t *, uint32_t, uint64_t)
{
	const uint8_t bytes[SMLM_STORE_NUMBER_BYTES] = { program.sets };

	need(!flash_model.masked, "the engine runs with the interrupts masked");
	if (program.sets != 0)
		need(smlm_store_change(&program.board->kept.store, 0, bytes,
		    sizeof(bytes), flash_model.now) == SMLM_STORE_SET_CHANGED,
		    "a value does not take what is set");
	program.sets = 0;
	program.runs++;
	return ((smlm_result_t){ .wake = program.wake });
}

/* A pass of the loop, and the instant until which the loop may sleep. */
static uint64_t
pass(board_t *board)
{
	const uint32_t sent = flash_model.sent, runs = program.runs;
	uint64_t wake;

	program.board = board;
	smlm_rp2_feed();
	wake = smlm_rp2_keep_run(&board->kept, NULL, 1).wake;
	need(flash_model.sent - sent <= 1, "a pass takes two operations");
	need(program.runs - runs == 1, "a pass is not one run of the engine");
	return (wake);
}

/* The program sets number, and the loop goes on until all of it is done; the passes. */
static uint32_t
save(board_t *board, uint8_t number)
{
	uint32_t passes = 0;
	uint64_t wake;

	program.sets = number;
	wake = pass(board);
	need(wake != SMLM_NEVER, "the loop is not told of a save that is owed");
	while (wake != SMLM_NEVER) {
		if (wake > flash_model.now)
			flash_model.now = wake;
		wake = pass(board);
		passes++;
	}
	return (passes);
}

/* The arena that the drivers leave, in this test, and a board that lists a number. */
static uint64_t memory[1024];
smlm_store_devices_t *smlm_rp2_kept;
static const smlm_device_t number_entry[] = {
	SMLM_STORE_NUMBER_ENTRY(&smlm_rp2_kept, 0) };
const smlm_board_t smlm_board = { .devices = number_entry, .device_count = 1 };

smlm_arena_t
smlm_rp2_take_drivers(uint32_t)
{
	return ((smlm_arena_t){ .base = memory, .bytes = sizeof(memory) });
}

/* A program without a kept value has the whole arena, and another what the room leaves. */
static void
check_the_arena(void)
{
	const uint32_t number = 1u << SMLM_KINDS_KIND_Store_number;
	smlm_arena_t arena;

	/* What the SRAM holds before a start is anything. */
	memset(memory, 0xA5, sizeof(memory));
	arena = smlm_rp2_keep_take(~number);
	need(smlm_rp2_kept == NULL && arena.base == memory &&
	    arena.bytes == sizeof(memory),
	    "a program that keeps nothing pays for the store");
	arena = smlm_rp2_keep_take(number);
	need((void *)smlm_rp2_kept == memory &&
	    arena.base == smlm_rp2_kept + 1 && (uint8_t *)arena.base +
	    arena.bytes == (uint8_t *)memory + sizeof(memory),
	    "the arena lies over what a program keeps");
}

/* The room as the start leaves it takes a value, and a start of an empty range its first. */
static void
check_the_room(void)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Store_number] = {
		[SMLM_KINDS_PARAMETER_Store_number_first] = -3,
		[SMLM_KINDS_PARAMETER_Store_number_key] = SMLM_STORE_KEY_BYTES };
	smlm_store_number_t place;

	number_entry->configure(number_entry->state, NULL, &place, parameters,
	    (const uint8_t *)"a key it", SMLM_KINDS_END_Store_number_keep);
	smlm_rp2_keep_start(smlm_rp2_kept);
	need(smlm_rp2_kept->store.state == SMLM_STORE_SAVING &&
	    (int32_t)number_entry->calls[SMLM_KINDS_OPERATION_Store_number_get](
	    &place, 0, 0, 0) == -3, "a value in the room is not its first");
}

static void
check_a_start(board_t *board)
{
	const uint64_t held = smlm_rp2_held_us;

	smlm_rp2_keep_start(&board->kept);
	need(pass(board) == SMLM_NEVER && flash_model.reads == 0,
	    "a store that never began has an operation");
	start(board, 0);
	need(pass(board) == SMLM_NEVER && flash_model.reads == 0 &&
	    flash_model.sent == 0,
	    "a program that keeps nothing has an operation");
	start(board, 1);
	need(board->kept.store.state == SMLM_STORE_SAVING && board->bytes[0] == 0,
	    "an erased range is not read as nothing kept");
	need(pass(board) == SMLM_NEVER && flash_model.sent == 0 &&
	    smlm_rp2_held_us == held,
	    "a start writes, or keeps the handlers off");
	program.wake = flash_model.now + 5;
	need(pass(board) == flash_model.now + 5,
	    "the loop sleeps beyond the program's own time");
	program.wake = SMLM_NEVER;
}

/*
 * The first save erases and writes, in two passes; the next fifteen write; and the one
 * behind them waits for its write's turn to be earned and erases the next unit.
 */
static void
check_saves(board_t *board)
{
	uint64_t held = smlm_rp2_held_us, set_at = flash_model.now;

	need(save(board, 1) == 2, "a first save is not an erase and a write");
	need(smlm_rp2_held_us - held ==
	    FLASH_MODEL_ERASE_US + FLASH_MODEL_PAGE_US,
	    "a first save keeps the handlers off for more than it needs");
	need(flash_model.now - set_at == REST_US + FLASH_MODEL_ERASE_US +
	    FLASH_MODEL_PAGE_US, "a first save comes late");

	held = smlm_rp2_held_us;
	for (uint8_t i = 2; i <= SMLM_RP2_FLASH_PAGES; i++)
		need(save(board, i) == 1, "a later save is not one write");
	need(smlm_rp2_held_us - held ==
	    (SMLM_RP2_FLASH_PAGES - 1) * FLASH_MODEL_PAGE_US,
	    "a later save keeps the handlers off for more than it needs");

	set_at = flash_model.now;
	need(save(board, 100) == 2, "a full unit is not left by an erase");
	need(flash_model.now - set_at > A_SECOND,
	    "a save beyond the allowance does not wait");
	start(board, 1);
	need(board->bytes[0] == 100, "a start does not read the last save");
	flash_model_need_rest_untouched();
}

/* A write that the flash does not take, and an operation that is refused, end saving. */
static void
check_failures(board_t *board)
{
	uint32_t before;

	flash_model.sticks = 0x80;
	save(board, 3);
	need(board->kept.store.state == SMLM_STORE_ENDED,
	    "a write that reads back otherwise passes for done");
	flash_model.sticks = 0;
	before = flash_model.sent;
	program.sets = 4;
	need(pass(board) == SMLM_NEVER && pass(board) == SMLM_NEVER &&
	    flash_model.sent == before, "saving goes on behind a failure");

	start(board, 1);
	flash_model.dma_reads = true;
	before = flash_model.sent;
	save(board, 5);
	need(board->kept.store.state == SMLM_STORE_ENDED &&
	    flash_model.sent == before, "a refused erase passes for done");
	flash_model.dma_reads = false;
}

int
main(void)
{
	static board_t board;
	static smlm_rp2_page_t unit[SMLM_RP2_FLASH_PAGES];

	flash_model_begin();
	for (uint32_t i = 0; i < SMLM_RP2_FLASH_STORE_UNITS; i++)
		need(smlm_rp2_flash_erase(SMLM_RP2_FLASH_STORE, i).end ==
		    SMLM_RP2_FLASH_DONE && smlm_rp2_flash_read(
		    SMLM_RP2_FLASH_STORE, i, 0, unit, SMLM_RP2_FLASH_PAGES),
		    "an erase did not end");
	flash_model.sent = flash_model.reads = 0;
	check_the_arena();
	check_the_room();
	flash_model.sent = flash_model.reads = 0;
	check_a_start(&board);
	check_saves(&board);
	check_failures(&board);
	return (0);
}
