/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The flash under the store, as spec/tla/Memory.tla has it, of real bits: an erase makes
 * every bit of a unit one and a write makes bits zero.  The names are the model's.
 *
 * A cell is a slot.  It is what a read of it may give: one content as a rule, and two
 * behind an erase that did not complete, a whole one and a torn one, between which each
 * start's read chooses anew.  A write that did not complete leaves its cell settled, whole
 * or torn, until the next operation on its unit, behind which it is chosen anew.
 *
 * Where an operation may leave one of several things, n chooses; each function gives
 * false, and changes nothing, for an n past the last.
 */

#ifndef STORE_MEMORY_H
#define	STORE_MEMORY_H

#include <stdbool.h>
#include <stdint.h>

#include "store_range.h"

enum { STORE_CELLS = SMLM_STORE_UNITS * SMLM_STORE_SLOTS };

typedef struct store_cell {
	smlm_store_slot_t	range[2];	/* what a read of it may give */
	uint32_t		readings;	/* of them, 1 or 2 */
	smlm_store_slot_t	half;		/* what a write that did not complete was to leave */
	bool			is_half;
	bool			clean;		/* an erase completed, and nothing was written since */
} store_cell_t;

typedef struct store_memory {
	store_cell_t	cells[STORE_CELLS];
} store_memory_t;

static inline uint32_t
store_cell_of(const smlm_range_op_t *op)
{
	return (op->unit * SMLM_STORE_SLOTS + op->slot);
}

/* Every cell is clean. */
void	store_memory_erase(store_memory_t *memory);

/* The cell reads as slot at every start, and takes no write. */
void	store_memory_put(store_memory_t *memory, uint32_t cell,
	    const smlm_store_slot_t *slot);

/* Reading n of the whole range: what a read of each cell then gives. */
bool	store_memory_reading(const store_memory_t *memory, uint32_t n,
	    const smlm_store_slot_t *cells[static STORE_CELLS]);

/* The write or the erase completes. */
bool	store_memory_completes(store_memory_t *memory, const smlm_range_op_t *op,
	    uint32_t n);

/* The write or the erase does not complete: it is cut, or refused. */
bool	store_memory_breaks_off(store_memory_t *memory, const smlm_range_op_t *op,
	    uint32_t n);

#endif /* !STORE_MEMORY_H */
