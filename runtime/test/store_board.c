/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "store_board.h"

#include <stdlib.h>
#include <string.h>

#include "smlmicro.h"

store_board_t *
store_board_new(void)
{
	store_board_t *board = calloc(1, sizeof(*board));

	if (board == NULL)
		abort();
	board->refuses = SMLM_RANGE_NOTHING;
	store_memory_erase(&board->memory);
	return (board);
}

static void
carry_out(store_board_t *board, const smlm_range_op_t *op)
{
	const bool succeeds = op->work != board->refuses;

	if (op->work == SMLM_RANGE_READ) {
		board->counts.reads++;
		memcpy(op->to, &board->memory.cells[store_cell_of(op)].range[0],
		    sizeof(smlm_store_slot_t));
	} else {
		board->counts.erases += op->work == SMLM_RANGE_ERASE;
		board->counts.writes += op->work == SMLM_RANGE_WRITE;
		if (op->work == SMLM_RANGE_WRITE)
			board->written_at = board->now;
		if (succeeds || (op->work == SMLM_RANGE_ERASE &&
		    board->reads_erased))
			store_memory_completes(&board->memory, op, 0);
		else
			store_memory_breaks_off(&board->memory, op, 0);
	}
	smlm_store_ended(&board->store, succeeds);
}

bool
store_board_step(store_board_t *board)
{
	const smlm_range_op_t op = smlm_store_next(&board->store, board->now);

	if (op.work == SMLM_RANGE_NOTHING)
		return (false);
	carry_out(board, &op);
	return (true);
}

/* Waits for what the store waits for, and carries it out. */
static void
go_on(store_board_t *board)
{
	const uint64_t wake = smlm_store_wake(&board->store);

	if (wake > board->now)
		board->now = wake;
	store_board_step(board);
}

void
store_board_run(store_board_t *board, uint64_t end)
{
	while (smlm_store_wake(&board->store) <= end)
		go_on(board);
	board->now = end;
}

void
store_board_settle(store_board_t *board)
{
	while (smlm_store_wake(&board->store) != SMLM_NEVER)
		go_on(board);
}

void
store_board_start(store_board_t *board, uint32_t values)
{
	memset(board->bytes, 0, sizeof(board->bytes));
	board->value = (smlm_store_value_t){
		.key = 1,
		.bytes = board->bytes,
		.kind = SMLM_STORE_VALUE_KIND_NUMBER,
		.most = SMLM_STORE_NUMBER_BYTES,
		.length = SMLM_STORE_NUMBER_BYTES,
	};
	board->now = 0;
	smlm_store_begin(&board->store, &board->value, values, STORE_BOARD_HZ,
	    STORE_BOARD_PACE);
	while (board->store.state == SMLM_STORE_READING)
		store_board_step(board);
}

void
store_board_set(store_board_t *board, uint32_t number)
{
	const uint8_t bytes[SMLM_STORE_NUMBER_BYTES] = {
		(uint8_t)number, (uint8_t)(number >> 8),
		(uint8_t)(number >> 16), (uint8_t)(number >> 24),
	};

	smlm_store_change(&board->store, 0, bytes, sizeof(bytes), board->now);
}

uint32_t
store_board_number(const store_board_t *board)
{
	const uint8_t *bytes = board->bytes;

	return (bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
	    (uint32_t)bytes[3] << 24);
}
