/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The flash under the store and under the log of rows, as spec/tla/Memory.tla has it, of
 * real bits: an erase makes every bit of a unit one and a write makes bits zero.  The names
 * are the model's.
 *
 * A cell is a slot, a page that says by itself whether it is whole.  It is what a read of
 * it may give: one content as a rule, and two behind an erase that did not complete, a whole
 * one and a torn one, between which each start's read chooses anew.  A write that did not
 * complete leaves its cell settled, whole or torn, until the next operation on its unit,
 * behind which it is chosen anew.
 *
 * Where an operation may leave one of several things, n chooses; each function gives
 * false, and changes nothing, for an n past the last.
 */

#ifndef RANGE_MEMORY_H
#define	RANGE_MEMORY_H

#include <stdbool.h>
#include <stdint.h>

#include "kept_page.h"
#include "range_op.h"

/* A range of few units and slots for a test of every order of events, or a board's store. */
enum {
#ifdef SMLM_TEST_RANGE_UNITS
	RANGE_UNITS = SMLM_TEST_RANGE_UNITS,
	RANGE_SLOTS = SMLM_TEST_RANGE_SLOTS,	/* of a unit */
#else
	RANGE_UNITS = SMLM_STORE_RANGE_UNITS,
	RANGE_SLOTS = SMLM_STORE_UNIT_SLOTS,
#endif
	RANGE_CELLS = RANGE_UNITS * RANGE_SLOTS,
};

typedef struct range_cell {
	smlm_kept_page_t	range[2];	/* what a read of it may give */
	uint32_t		readings;	/* of them, 1 or 2 */
	smlm_kept_page_t	half;		/* what a write that did not complete was to leave */
	bool			is_half;
	bool			clean;		/* an erase completed, and nothing was written since */
} range_cell_t;

typedef struct range_memory {
	range_cell_t	cells[RANGE_CELLS];
} range_memory_t;

static inline uint32_t
range_cell_of(const smlm_range_op_t *op)
{
	return (op->unit * RANGE_SLOTS + op->slot);
}

/* Every cell is clean. */
void	range_memory_erase(range_memory_t *memory);

/* The cell reads as slot at every start, and takes no write. */
void	range_memory_put(range_memory_t *memory, uint32_t cell,
	    const smlm_kept_page_t *slot);

/* Reading n of the whole range: what a read of each cell then gives. */
bool	range_memory_reading(const range_memory_t *memory, uint32_t n,
	    const smlm_kept_page_t *cells[static RANGE_CELLS]);

/* Whether some read of the cell gives a whole page. */
bool	range_memory_may_be_whole(const range_memory_t *memory, uint32_t cell);

/* The write or the erase completes. */
bool	range_memory_completes(range_memory_t *memory, const smlm_range_op_t *op,
	    uint32_t n);

/* The write or the erase does not complete: it is cut, or refused. */
bool	range_memory_breaks_off(range_memory_t *memory, const smlm_range_op_t *op,
	    uint32_t n);

#endif /* !RANGE_MEMORY_H */
