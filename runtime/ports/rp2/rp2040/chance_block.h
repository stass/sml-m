/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What chance.c reads on the RP2040: the state of the ring oscillator's output, one bit
 * at a read (datasheet, 2.17.5).  The oscillator runs from the chip's power-up on, and
 * not from the crystal, which the processor's clock comes from.
 *
 * Reads are 10 microseconds apart, 18 periods of the oscillator at its slowest, 1.8 MHz.
 * There are eight for each bit of a start: read at an even beat, a bit follows for the
 * most part from the oscillator's phase and rate, and only what these wander is new.
 */

#ifndef SMLM_RP2_CHANCE_BLOCK_H
#define	SMLM_RP2_CHANCE_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/structs/rosc.h"

enum { CHANCE_BLOCK_READS = 256, CHANCE_BLOCK_APART_US = 10 };

static inline void
chance_block_begin(void)
{
}

static inline bool
chance_block_ready(void)
{
	return (true);
}

static inline uint32_t
chance_block_read(uint32_t number)
{
	(void)number;
	return (rosc_hw->randombit);
}

static inline void
chance_block_end(void)
{
}

#endif /* !SMLM_RP2_CHANCE_BLOCK_H */
