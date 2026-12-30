/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What chance.c reads on the RP2350: the six words of samples that the random number
 * generator takes of a ring oscillator of its own (datasheet, 12.12), in both modes.
 *
 * With its checks and its correction on, the generator takes a time that nothing
 * bounds.  With them off its 192 samples take a fixed time, 128 microseconds at 100
 * cycles a sample; the least it allows then is 17.  The words are zeros until all
 * samples are there, and the read of the last clears them.
 */

#ifndef SMLM_RP2_CHANCE_BLOCK_H
#define	SMLM_RP2_CHANCE_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/structs/trng.h"

enum {
	CHANCE_BLOCK_READS = 6,
	CHANCE_BLOCK_APART_US = 0,
	CHANCE_BLOCK_SAMPLE_CYCLES = 100,
};

static inline void
chance_block_begin(void)
{
	trng_hw->trng_debug_control = TRNG_TRNG_DEBUG_CONTROL_VNC_BYPASS_BITS |
	    TRNG_TRNG_DEBUG_CONTROL_TRNG_CRNGT_BYPASS_BITS |
	    TRNG_TRNG_DEBUG_CONTROL_AUTO_CORRELATE_BYPASS_BITS;
	trng_hw->sample_cnt1 = CHANCE_BLOCK_SAMPLE_CYCLES;
	trng_hw->rng_icr = UINT32_MAX;
	trng_hw->rnd_source_enable = TRNG_RND_SOURCE_ENABLE_RND_SRC_EN_BITS;
}

static inline bool
chance_block_ready(void)
{
	return ((trng_hw->rng_isr & TRNG_RNG_ISR_EHR_VALID_BITS) != 0);
}

static inline uint32_t
chance_block_read(uint32_t number)
{
	return (trng_hw->ehr_data[number]);
}

static inline void
chance_block_end(void)
{
	trng_hw->rnd_source_enable = 0;
	/* The checks are on again for whoever asks next. */
	trng_hw->trng_debug_control = 0;
}

#endif /* !SMLM_RP2_CHANCE_BLOCK_H */
