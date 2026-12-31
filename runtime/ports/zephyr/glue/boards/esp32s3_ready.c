/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ESP32-S3's part of the ready-made firmware: what the chip says of its start and
 * of its flash, the slot's place in the address space, and the firmware's watchdog.
 * Nothing here can write flash: the loader in the chip's ROM does, while no firmware runs.
 *
 * SMLM_ZEPHYR_SEED_FEEDS_UNSEEN feeds the watchdog without a look at the engine's stack.
 */

#include <esp_attr.h>
#include <esp_rom_spiflash.h>
#include <esp_rom_sys.h>
#include <hal/cache_hal.h>
#include <hal/cache_ll.h>
#include <hal/mmu_hal.h>
#include <hal/wdt_hal.h>
#include <zephyr/device.h>
#include <zephyr/drivers/clock_control.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "smlm_slot.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

/*
 * Defaults of the port's Kconfig.  Kconfig takes the first that it reads, so one of
 * the kernel's or the board's could win.
 */
BUILD_ASSERT(CONFIG_ESP32S3_INSTRUCTION_CACHE_SIZE == 0x8000,
    "the code of an exchange stays in the cache of flash");
BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC == 1000000,
    "a sleep of no length is shorter than an exchange");

/* ---- the chip's words ---------------------------------------------------- */

uint32_t
smlm_zephyr_reset_reason(void)
{
	return ((uint32_t)esp_rom_get_reset_reason(0));
}

/* As the part answered the vendor's start, which asks it before the kernel runs. */
uint32_t
smlm_zephyr_flash_identity(void)
{
	return (g_rom_flashchip.device_id);
}

/* ---- the slot ------------------------------------------------------------ */

#define	SLOT_AT		SMLM_SLOT_ESP32S3_HEADER_ADDRESS
#define	SLOT_BYTES	(SMLM_SLOT_ESP32S3_ERASE_BYTES + SMLM_SLOT_ESP32S3_CAPACITY)

/*
 * Where the slot is read: 16 MB into the addresses of data in flash.  Code and data share
 * one table of pages, which the firmware fills from its beginning on, a page for
 * each of its own; and the firmware ends below the slot.
 */
#define	SLOT_READ_AT	(SOC_DROM_LOW + 0x1000000)

BUILD_ASSERT(CONFIG_MMU_PAGE_SIZE == SMLM_SLOT_ESP32S3_PAGE_BYTES,
    "the page by which flash has a place in the address space");
BUILD_ASSERT(SLOT_AT % CONFIG_MMU_PAGE_SIZE == 0, "the slot begins at a page");
BUILD_ASSERT(SLOT_AT + 4 * CONFIG_MMU_PAGE_SIZE <= 0x1000000,
    "the firmware's own pages end below the slot's");

/*
 * No byte of flash is read between the two calls of the cache, code among them, so this
 * runs in RAM with interrupts masked, as the vendor's own code does it.  Once, in the
 * kernel's start, before there is a thread that could read the slot: the ROM's routines
 * for the cache call on through a table of its own, which no bound of a stack follows.
 */
static int IRAM_ATTR __noinline
map_slot(void)
{
	const unsigned int key = irq_lock();
	uint32_t mapped;

	cache_hal_suspend(CACHE_LL_LEVEL_EXT_MEM, CACHE_TYPE_ALL);
	mmu_hal_map_region(0, MMU_TARGET_FLASH0, SLOT_READ_AT, SLOT_AT, SLOT_BYTES,
	    &mapped);
	cache_ll_l1_enable_bus(0, cache_ll_l1_get_bus(0, SLOT_READ_AT, SLOT_BYTES));
	(void)cache_hal_invalidate_addr(SLOT_READ_AT, SLOT_BYTES);
	cache_hal_resume(CACHE_LL_LEVEL_EXT_MEM, CACHE_TYPE_ALL);
	irq_unlock(key);
	return (0);
}

SYS_INIT(map_slot, PRE_KERNEL_2, 0);

smlm_zephyr_slot_t
smlm_zephyr_slot(void)
{
	return ((smlm_zephyr_slot_t){
	    .base = (const uint8_t *)SLOT_READ_AT,
	    .unit_bytes = SMLM_SLOT_ESP32S3_ERASE_BYTES,
	    .block_bytes = SMLM_SLOT_ESP32S3_WRITE_BYTES,
	    .capacity = SMLM_SLOT_ESP32S3_CAPACITY });
}

/* ---- the watchdog --------------------------------------------------------- */

/*
 * The chip's second main watchdog, by the vendor's functions.  Its one stage resets the
 * chip's digital part, the peripherals with the processor.  Zephyr's driver puts an
 * interrupt before that, whose handler feeds the watchdog; so that driver is left out, and
 * nothing here has an interrupt.
 */
#define	WATCHDOG	DT_NODELABEL(wdt1)

BUILD_ASSERT(!DT_NODE_HAS_STATUS_OKAY(WATCHDOG),
    "the second main watchdog has one user, this file");

/* A tick of half a millisecond, from the bus's 80 MHz. */
enum { CLOCKS_IN_TICK = 40000, TICKS_IN_MS = 2 };

static wdt_hal_context_t watchdog;

bool
smlm_zephyr_watchdog_start(void)
{
	const struct device *const clock = DEVICE_DT_GET(DT_CLOCKS_CTLR(WATCHDOG));

	if (!device_is_ready(clock) || clock_control_on(clock,
	    (clock_control_subsys_t)DT_CLOCKS_CELL(WATCHDOG, offset)) < 0)
		return (false);
	wdt_hal_init(&watchdog, WDT_MWDT1, CLOCKS_IN_TICK, false);
	wdt_hal_write_protect_disable(&watchdog);
	wdt_hal_config_stage(&watchdog, WDT_STAGE0,
	    SMLM_ZEPHYR_WATCHDOG_MS * TICKS_IN_MS, WDT_STAGE_ACTION_RESET_SYSTEM);
	wdt_hal_enable(&watchdog);
	wdt_hal_write_protect_enable(&watchdog);
	smlm_zephyr_watchdog_feed();
	return (true);
}

/* This core limits no stack, so each feed looks whether the engine's kept its bounds. */
void
smlm_zephyr_watchdog_feed(void)
{
#ifndef SMLM_ZEPHYR_SEED_FEEDS_UNSEEN
	smlm_zephyr_stack_check();
#endif
	wdt_hal_write_protect_disable(&watchdog);
	wdt_hal_feed(&watchdog);
	wdt_hal_write_protect_enable(&watchdog);
}
