/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the firmware whose power is cut (cut_pico.c) reads of its chip beside the serial
 * line and the operations on flash.  The played rig has a model in place of this file.
 */

#ifndef SMLM_RP2_CUT_PICO_BLOCK_H
#define	SMLM_RP2_CUT_PICO_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/regs/addressmap.h"
#include "hardware/structs/vreg_and_chip_reset.h"

#include "chip.h"
#include "smlm_slot.h"

enum {
	PICO_FLASH_BYTES = 0x200000,	/* the least of a board with this chip */
	PICO_RANGE = SMLM_CHIP_SLOT(STORE_ADDRESS) - XIP_BASE,
};

/* The flash at an offset, past the cache. */
static inline const volatile void *
pico_block_past_cache(uint32_t offset)
{
	return ((const volatile void *)(XIP_NOCACHE_NOALLOC_BASE + offset));
}

/*
 * Whether the chip's last reset but for the watchdog's was the one of its supply.  A reset
 * by the watchdog may leave this as it was, so that the power was gone is for the board to
 * say that measured it.
 */
static inline bool
pico_block_had_power_on(void)
{
	return ((vreg_and_chip_reset_hw->chip_reset &
	    VREG_AND_CHIP_RESET_CHIP_RESET_HAD_POR_BITS) != 0);
}

#endif /* !SMLM_RP2_CUT_PICO_BLOCK_H */
