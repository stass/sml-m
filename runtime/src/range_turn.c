/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "range_turn.h"

#include <stddef.h>

#include "smlmicro.h"

static smlm_range_op_t
next_of(smlm_range_turn_t *turn, smlm_range_owner_t owner, uint64_t now)
{
	switch (owner) {
	case SMLM_RANGE_OWNER_STORE:
		if (turn->store != NULL)
			return (smlm_store_next(turn->store, now));
		break;
	case SMLM_RANGE_OWNER_ROWS:
		if (turn->rows != NULL)
			return (smlm_rows_log_next(turn->rows, now));
		break;
	}
	return ((smlm_range_op_t){ .work = SMLM_RANGE_NOTHING });
}

static smlm_range_owner_t
other_than(smlm_range_owner_t owner)
{
	return (owner == SMLM_RANGE_OWNER_STORE ? SMLM_RANGE_OWNER_ROWS :
	    SMLM_RANGE_OWNER_STORE);
}

smlm_range_turn_op_t
smlm_range_turn_next(smlm_range_turn_t *turn, uint64_t now)
{
	smlm_range_turn_op_t next = {
		.owner = other_than(turn->last),
		.op = { .work = SMLM_RANGE_NOTHING },
	};

#ifndef SMLM_RANGE_SEED_TWO_OUT
	if (turn->is_out)
		return (next);
#else
	/* Seeded fault: one has an operation beside the other's that has not ended. */
#endif
#ifdef SMLM_RANGE_SEED_STORE_FIRST
	/* Seeded fault: the store has every turn that it can take. */
	next.owner = SMLM_RANGE_OWNER_STORE;
#endif
	next.op = next_of(turn, next.owner, now);
	if (next.op.work == SMLM_RANGE_NOTHING) {
		next.owner = other_than(next.owner);
		next.op = next_of(turn, next.owner, now);
	}
	if (next.op.work != SMLM_RANGE_NOTHING) {
		turn->last = next.owner;
		turn->is_out = true;
	}
	return (next);
}

uint64_t
smlm_range_turn_wake(const smlm_range_turn_t *turn)
{
	uint64_t store = SMLM_NEVER, rows = SMLM_NEVER;

	if (turn->is_out)
		return (SMLM_NEVER);
	if (turn->store != NULL)
		store = smlm_store_wake(turn->store);
	if (turn->rows != NULL)
		rows = smlm_rows_log_wake(turn->rows);
#ifdef SMLM_RANGE_SEED_DEADLINE_SLEPT
	/* Seeded fault: the loop wakes for a page that is due, and for no deadline. */
	if (rows != 0)
		rows = SMLM_NEVER;
#endif
	return (store < rows ? store : rows);
}

void
smlm_range_turn_ended(smlm_range_turn_t *turn, bool succeeded)
{
	turn->is_out = false;
	switch (turn->last) {
	case SMLM_RANGE_OWNER_STORE:
		smlm_store_ended(turn->store, succeeded);
		break;
	case SMLM_RANGE_OWNER_ROWS:
		smlm_rows_log_ended(turn->rows, succeeded);
		break;
	}
}
