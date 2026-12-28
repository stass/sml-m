/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the Bangle.js 2 gives the ready-made firmware in place of a board with flash to
 * write: the slot and the mark in RAM, the watchdog of the maker's loader, and a start
 * that goes by the mark alone; the button, the motor and a number drawn at random.
 */

#include <zephyr/devicetree.h>
#include <zephyr/linker/devicetree_regions.h>
#include <zephyr/random/random.h>
#include <zephyr/toolchain.h>

#include <mdk/nrf.h>

#include "banglejs2.h"
#include "chip_slot.h"
#include "smlm_zephyr_ready.h"

#define	MARK	DT_NODELABEL(mark_ram)
#define	SLOT	DT_NODELABEL(slot_ram)
#define	OF_REGION(node)	Z_GENERIC_SECTION(LINKER_DT_NODE_REGION_NAME(node))

enum { SLOT_BYTES = CHIP_SLOT(ERASE_BYTES) + CHIP_SLOT(CAPACITY) };

BUILD_ASSERT(DT_REG_ADDR(MARK) == CHIP_SLOT(MARK_ADDRESS) &&
    DT_REG_SIZE(MARK) == SMLM_ZEPHYR_MARK_BYTES, "the mark's place");
BUILD_ASSERT(DT_REG_ADDR(SLOT) == CHIP_SLOT(HEADER_ADDRESS) &&
    DT_REG_SIZE(SLOT) == SLOT_BYTES, "the slot's place");
BUILD_ASSERT(DT_REG_ADDR(DT_CHOSEN(zephyr_sram)) +
    DT_REG_SIZE(DT_CHOSEN(zephyr_sram)) <= DT_REG_ADDR(MARK),
    "the RAM that a start of the firmware writes");

/* Regions of the link that the kernel's start neither clears nor fills. */
static uint8_t mark[SMLM_ZEPHYR_MARK_BYTES] OF_REGION(MARK);
static uint8_t slot[SLOT_BYTES] OF_REGION(SLOT);

/*
 * The maker's loader, which has run since the reset, may have erased the chip's record
 * of it, and no reset but the firmware's own leaves a mark with its check.  So the
 * record is not asked, and a start after the watchdog's reset opens no load mode.
 */
smlm_zephyr_start_t
smlm_zephyr_board_start(void)
{
	return ((smlm_zephyr_start_t){ .software = true });
}

void
smlm_zephyr_restart(void)
{
	__DSB();
	smlm_zephyr_reset_now();
}

uint8_t *
smlm_zephyr_mark(void)
{
	return (mark);
}

smlm_zephyr_slot_t
smlm_zephyr_slot(void)
{
	return ((smlm_zephyr_slot_t){ .base = slot,
	    .unit_bytes = CHIP_SLOT(ERASE_BYTES),
	    .block_bytes = CHIP_SLOT(WRITE_BYTES),
	    .capacity = CHIP_SLOT(CAPACITY),
	    .erase_first = CHIP_ERASES_FIRST });
}

/* Nothing below refuses what lies outside the slot, so both do. */
static bool
is_in_slot(uint32_t offset, size_t count)
{
	return (offset <= SLOT_BYTES && count <= SLOT_BYTES - offset);
}

bool
smlm_zephyr_slot_erase(uint32_t offset)
{
	if (!is_in_slot(offset, CHIP_SLOT(ERASE_BYTES)))
		return (false);
	__builtin_memset(slot + offset, SMLM_SLOT_ERASED_BYTE,
	    CHIP_SLOT(ERASE_BYTES));
	return (true);
}

bool
smlm_zephyr_slot_write(uint32_t offset, const uint8_t *bytes, size_t count)
{
	if (!is_in_slot(offset, count))
		return (false);
	__builtin_memcpy(slot + offset, bytes, count);
	return (true);
}

/* It runs since before the firmware, whose first code has looked at it. */
bool
smlm_zephyr_watchdog_start(void)
{
	return (smlm_ready_watchdog_ms == SMLM_BANGLEJS2_WATCHDOG_MS);
}

void
smlm_zephyr_watchdog_feed(void)
{
	(void)smlm_banglejs2_feed();
}

bool
smlm_zephyr_feed_released(void)
{
	return (smlm_banglejs2_feed());
}

void
smlm_zephyr_motor(bool runs)
{
	const uint32_t motor = 1u << SMLM_BANGLEJS2_MOTOR;

	if (runs)
		NRF_P0->OUTSET = motor;
	else
		NRF_P0->OUTCLR = motor;
}

uint32_t
smlm_zephyr_draw(void)
{
	return (sys_rand32_get());
}
