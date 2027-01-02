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

void
smlm_rp2_keep_next(smlm_store_devices_t *kept, uint64_t now)
{
	const smlm_range_op_t op = smlm_store_devices_next(kept, now);

	if (op.work != SMLM_RANGE_NOTHING)
		smlm_store_ended(&kept->store,
		    smlm_rp2_flash_perform(SMLM_RP2_FLASH_STORE, &op));
}

void
smlm_rp2_keep_start(smlm_store_devices_t *kept)
{
	while (kept->store.state == SMLM_STORE_READING)
		smlm_rp2_keep_next(kept, 0);
}
