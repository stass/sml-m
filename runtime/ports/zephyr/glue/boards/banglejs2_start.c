/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The first code of a start of the Bangle.js 2.
 *
 * It holds the start to what the way back rests on: the watchdog that the maker's
 * loader started, and flash that nothing writes before the next reset.  Where either
 * is missing it resets the chip into the loader, which opens for a held button.
 *
 * It runs on the stack that it is entered with, before static storage has its values
 * and before SystemInit.  So it keeps nothing in storage and calls nothing.
 *
 * Seeds: SMLM_BANGLEJS2_SEED_ANY_RELOAD takes a watchdog whatever its reload registers
 * are, _PAGE_SHORT leaves the last page of flash open, _LOWER_OPEN its lower half,
 * _NOT_READ_BACK takes flash for closed, and _FIRST_REGIONS closes it with the regions
 * that a loader uses.
 */

#include <stdbool.h>
#include <stdint.h>

#include <mdk/nrf.h>

#include "banglejs2.h"

enum {
	/* Ticks of the slow clock, as the loader writes them. */
	WATCHDOG_TICKS = SMLM_BANGLEJS2_WATCHDOG_MS / 1000 * 32768,
	/* The most that a region of the access control covers: half of flash. */
	HALF_OF_FLASH = 0x80000,
#ifdef SMLM_BANGLEJS2_SEED_PAGE_SHORT
	UPPER_BYTES = HALF_OF_FLASH - 4096,
#else
	UPPER_BYTES = HALF_OF_FLASH,
#endif
	/*
	 * The last two of eight.  A region takes one write until a reset, and a
	 * loader closes its own pages with the first ones.
	 */
#ifdef SMLM_BANGLEJS2_SEED_FIRST_REGIONS
	LOWER_REGION = 0,
#else
	LOWER_REGION = 6,
#endif
	UPPER_REGION = LOWER_REGION + 1,
	/* An output that nothing reads, and the button's input. */
	OUTPUT = GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos |
	    GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos,
	BUTTON_INPUT = GPIO_PIN_CNF_DIR_Input << GPIO_PIN_CNF_DIR_Pos |
	    GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos |
	    GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos,
};

/* Inlined, so that the one function that a start calls is all that has to be read. */
#define	INLINE	static inline __attribute__((always_inline))

INLINE bool	is_the_loaders_watchdog(void);
INLINE bool	close_flash(uint32_t region, uint32_t start, uint32_t bytes);
INLINE void	switch_off(uint32_t pad);

void
soc_early_reset_hook(void)
{
	__disable_irq();
	if (!is_the_loaders_watchdog() ||
#ifndef SMLM_BANGLEJS2_SEED_LOWER_OPEN
	    !close_flash(LOWER_REGION, 0, HALF_OF_FLASH) ||
#endif
	    !close_flash(UPPER_REGION, HALF_OF_FLASH, UPPER_BYTES))
		NVIC_SystemReset();

	switch_off(SMLM_BANGLEJS2_SCREEN);
	switch_off(SMLM_BANGLEJS2_BACKLIGHT);
	switch_off(SMLM_BANGLEJS2_MOTOR);
	SMLM_BANGLEJS2_BUTTON_PORT->PIN_CNF[SMLM_BANGLEJS2_BUTTON] = BUTTON_INPUT;
}

/* Whether the watchdog runs, through sleep too, for five seconds after each feed. */
INLINE bool
is_the_loaders_watchdog(void)
{
	if (NRF_WDT->RUNSTATUS != WDT_RUNSTATUS_RUNSTATUS_Running ||
	    (NRF_WDT->CONFIG & WDT_CONFIG_SLEEP_Msk) !=
	    WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos ||
	    NRF_WDT->CRV != WATCHDOG_TICKS)
		return (false);
#ifdef SMLM_BANGLEJS2_SEED_ANY_RELOAD
	return (true);
#else
	/* With a second register to write, one feeder would feed nothing. */
	return (NRF_WDT->RREN == WDT_RREN_RR0_Msk);
#endif
}

/* Keeps a range of flash from being written until the next reset; whether it is kept. */
INLINE bool
close_flash(uint32_t region, uint32_t start, uint32_t bytes)
{
	const uint32_t no_writes =
	    ACL_ACL_PERM_WRITE_Disable << ACL_ACL_PERM_WRITE_Pos;

	NRF_ACL->ACL[region].ADDR = start;
	NRF_ACL->ACL[region].SIZE = bytes;
	NRF_ACL->ACL[region].PERM = no_writes;
	__DSB();
#ifdef SMLM_BANGLEJS2_SEED_NOT_READ_BACK
	return (true);
#else
	return (NRF_ACL->ACL[region].ADDR == start &&
	    NRF_ACL->ACL[region].SIZE == bytes &&
	    NRF_ACL->ACL[region].PERM == no_writes);
#endif
}

INLINE void
switch_off(uint32_t pad)
{
	NRF_P0->OUTCLR = 1u << pad;
	NRF_P0->PIN_CNF[pad] = OUTPUT;
}
