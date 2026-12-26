/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The range of flash that a loaded program has, over Zephyr's flash map, which
 * refuses what lies outside it.  Only a start without an engine writes it.
 */

#include <zephyr/devicetree.h>
#include <zephyr/storage/flash_map.h>

#include "smlm_slot.h"
#include "smlm_zephyr_ready.h"

#define	SLOT		DT_NODELABEL(slot1_partition)
#define	FLASH		DT_CHOSEN(zephyr_flash)

BUILD_ASSERT(DT_REG_ADDR(SLOT) == SMLM_SLOT_NRF52840_HEADER_ADDRESS,
    "the slot's place");
BUILD_ASSERT(DT_REG_SIZE(SLOT) >= SMLM_SLOT_NRF52840_ERASE_BYTES +
    SMLM_SLOT_NRF52840_CAPACITY, "the slot's size");
BUILD_ASSERT(DT_PROP(FLASH, erase_block_size) ==
    SMLM_SLOT_NRF52840_ERASE_BYTES &&
    DT_PROP(FLASH, write_block_size) == SMLM_SLOT_NRF52840_WRITE_BYTES,
    "the flash's units");

static const struct flash_area *const area =
    PARTITION(slot1_partition);

smlm_zephyr_range_t
smlm_zephyr_slot(void)
{
	return ((smlm_zephyr_range_t){
	    .base = (uint8_t *)DT_REG_ADDR(SLOT),
	    .bytes = SMLM_SLOT_NRF52840_ERASE_BYTES +
	    SMLM_SLOT_NRF52840_CAPACITY });
}

bool
smlm_zephyr_slot_erase(uint32_t offset)
{
	return (flash_area_erase(area, offset,
	    SMLM_SLOT_NRF52840_ERASE_BYTES) == 0);
}

bool
smlm_zephyr_slot_write(uint32_t offset, const uint8_t *bytes, size_t count)
{
	return (flash_area_write(area, offset, bytes, count) == 0);
}
