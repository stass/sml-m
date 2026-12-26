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

#include "chip_slot.h"
#include "smlm_zephyr_ready.h"

#define	SLOT		DT_NODELABEL(slot1_partition)
#define	FLASH		DT_CHOSEN(zephyr_flash)

BUILD_ASSERT(DT_REG_ADDR(SLOT) == CHIP_SLOT(HEADER_ADDRESS),
    "the slot's place");
BUILD_ASSERT(DT_REG_SIZE(SLOT) >= CHIP_SLOT(ERASE_BYTES) +
    CHIP_SLOT(CAPACITY), "the slot's size");
BUILD_ASSERT(DT_PROP(FLASH, erase_block_size) == CHIP_SLOT(ERASE_BYTES) &&
    DT_PROP(FLASH, write_block_size) == CHIP_SLOT(WRITE_BYTES),
    "the flash's units");
#ifdef CONFIG_SOC_FLASH_NRF_RRAM
BUILD_ASSERT(CONFIG_NRF_RRAM_WRITE_BUFFER_SIZE <= 1,
    "a write has taken hold once it returns");
#endif

static const struct flash_area *const area =
    PARTITION(slot1_partition);

smlm_zephyr_slot_t
smlm_zephyr_slot(void)
{
	return ((smlm_zephyr_slot_t){
	    .base = (const uint8_t *)DT_REG_ADDR(SLOT),
	    .unit_bytes = CHIP_SLOT(ERASE_BYTES),
	    .block_bytes = CHIP_SLOT(WRITE_BYTES),
	    .capacity = CHIP_SLOT(CAPACITY),
	    .erase_first = CHIP_ERASES_FIRST });
}

bool
smlm_zephyr_slot_erase(uint32_t offset)
{
	return (flash_area_erase(area, offset, CHIP_SLOT(ERASE_BYTES)) == 0);
}

bool
smlm_zephyr_slot_write(uint32_t offset, const uint8_t *bytes, size_t count)
{
	return (flash_area_write(area, offset, bytes, count) == 0);
}
