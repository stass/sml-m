/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Seed: SMLM_ZEPHYR_SEED_UNMARKED_SLOT reads the slot in every start. */

#include "ram_start.h"
#include "app_image.h"

const uint32_t smlm_ready_watchdog_ms = SMLM_ZEPHYR_WATCHDOG_MS;

smlm_ready_start_t
smlm_ready_ram_start(const smlm_zephyr_slot_t *slot, uint32_t number)
{
	smlm_ready_start_t start = { .slot = SMLM_SLOT_SLOT_STATE_NONE };

#ifdef SMLM_ZEPHYR_SEED_UNMARKED_SLOT
	number = SMLM_SLOT_NO_NUMBER + 1;
#endif
	if (number != SMLM_SLOT_NO_NUMBER)
		start = smlm_ready_start(slot->base, slot->unit_bytes,
		    slot->base + slot->unit_bytes, slot->capacity);
	if (start.slot != SMLM_SLOT_SLOT_STATE_PRESENT)
		start.image = smlm_zephyr_app_image();
	return (start);
}
