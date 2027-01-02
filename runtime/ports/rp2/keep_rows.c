/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The store's operations and the log's in turn on the board's flash: keep_rows.h. */

#include "flash.h"
#include "keep.h"
#include "keep_rows.h"

/* A page of the log is a page of the flash, of the same number in its unit. */
static_assert(SMLM_ROWS_PAGE_BYTES == SMLM_RP2_FLASH_PAGE_BYTES &&
    SMLM_ROWS_UNIT_PAGES == SMLM_RP2_FLASH_PAGES);

static smlm_rp2_flash_range_t
range_of(smlm_range_owner_t owner)
{
	switch (owner) {
	case SMLM_RANGE_OWNER_STORE:
		break;
	case SMLM_RANGE_OWNER_ROWS:
#ifndef SMLM_RP2_SEED_ROWS_ONE_RANGE
		return (SMLM_RP2_FLASH_ROWS);
#else
		/* Seeded fault: the log's operations go to the store's range. */
		break;
#endif
	}
	return (SMLM_RP2_FLASH_STORE);
}

static void
take_one(smlm_rp2_keep_rows_t *both, uint64_t now)
{
	const smlm_range_turn_op_t next = smlm_range_turn_next(&both->turn,
	    now);

	if (next.op.work != SMLM_RANGE_NOTHING)
		smlm_range_turn_ended(&both->turn,
		    smlm_rp2_flash_perform(range_of(next.owner), &next.op));
}

void
smlm_rp2_keep_rows_next(smlm_rp2_keep_rows_t *both, uint64_t now)
{
	smlm_store_devices_at(both->kept, now);
	take_one(both, now);
#ifdef SMLM_RP2_SEED_ROWS_TWICE
	/* Seeded fault: a pass takes the other's operation too. */
	take_one(both, now);
#endif
}
