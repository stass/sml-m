/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The store's operations on the board's flash: keep.h. */

#include "flash.h"
#include "keep.h"

/* A slot of the store is a page of the flash, of the same number in its unit. */
static_assert(SMLM_STORE_SLOT_BYTES == SMLM_RP2_FLASH_PAGE_BYTES &&
    SMLM_STORE_SLOTS == SMLM_RP2_FLASH_PAGES &&
    SMLM_STORE_UNITS == SMLM_RP2_FLASH_STORE_UNITS);

static bool
succeeded(smlm_rp2_flash_done_t done)
{
#ifndef SMLM_RP2_SEED_KEEP_DIFFERENT
	return (done.end == SMLM_RP2_FLASH_DONE);
#else
	/* Seeded fault: a write that reads back otherwise passes for done. */
	return (done.end != SMLM_RP2_FLASH_REFUSED);
#endif
}

static bool
perform(const smlm_range_op_t *op)
{
	switch (op->work) {
	case SMLM_RANGE_NOTHING:
		break;
	case SMLM_RANGE_READ:
		return (smlm_rp2_flash_read(SMLM_RP2_FLASH_STORE, op->unit,
		    op->slot, (smlm_rp2_page_t *)op->to, 1));
	case SMLM_RANGE_ERASE:
		return (succeeded(smlm_rp2_flash_erase(SMLM_RP2_FLASH_STORE,
		    op->unit)));
	case SMLM_RANGE_WRITE:
		return (succeeded(smlm_rp2_flash_write(SMLM_RP2_FLASH_STORE,
		    op->unit, op->slot, (const smlm_rp2_page_t *)op->from, 1)));
	}
	return (false);
}

void
smlm_rp2_keep_next(smlm_store_devices_t *kept, uint64_t now)
{
	const smlm_range_op_t op = smlm_store_devices_next(kept, now);

	if (op.work != SMLM_RANGE_NOTHING)
		smlm_store_ended(&kept->store, perform(&op));
}

void
smlm_rp2_keep_start(smlm_store_devices_t *kept)
{
	while (kept->store.state == SMLM_STORE_READING)
		smlm_rp2_keep_next(kept, 0);
}
