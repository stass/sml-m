/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A wave in the counts of a PWM slice.  A count is a whole number of cycles of the
 * chip's system clock: the slice's divider.
 */

#ifndef SMLM_RP2_PWM_WAVE_H
#define	SMLM_RP2_PWM_WAVE_H

#include <stdbool.h>
#include <stdint.h>

#include "chip.h"

/*
 * So many cycles of the clock take so many nanoseconds, both whole, where one cycle
 * alone may not.  A time is computed in cycles times SMLM_RP2_WAVE_SPAN_NS, which
 * loses nothing, and the count alone is rounded.
 */
#define	SMLM_RP2_WAVE_SPAN_NS		40u
#define	SMLM_RP2_WAVE_SPAN_CYCLES	(SMLM_CHIP_CLOCK_HZ / 25000000u)
static_assert(SMLM_CHIP_CLOCK_HZ % 25000000 == 0, "whole cycles in the span");

/*
 * The most counts of a period: the level of a pad held high is one above the
 * counter's last value, and both have 16 bits.
 */
#define	SMLM_RP2_WAVE_COUNTS	UINT16_MAX
#define	SMLM_RP2_WAVE_DIVIDERS	255u

/*
 * The periods an output makes, in nanoseconds: at the least, 125 counts of the
 * RP2040 and 150 of the RP2350.  A faster wave radiates and loads the board's supply.
 */
#define	SMLM_RP2_WAVE_LEAST_NS	1000u
#define	SMLM_RP2_WAVE_GREATEST_NS	(SMLM_RP2_WAVE_DIVIDERS *	\
	SMLM_RP2_WAVE_COUNTS * SMLM_RP2_WAVE_SPAN_NS / SMLM_RP2_WAVE_SPAN_CYCLES)

typedef struct smlm_rp2_wave {
	uint16_t	counts;		/* of a period */
	uint16_t	level;		/* the counts that are high */
	uint8_t		divider;
} smlm_rp2_wave_t;

/*
 * The wave of the nearest period and high time, of at most the period, at the
 * least divider that holds the period.  False for a period that no divider
 * holds, and for a high time that is neither 0 nor the period and would be
 * rounded to it.  No product passes 32 bits behind the test of the period.
 */
[[nodiscard]] static inline bool
smlm_rp2_wave_of(uint32_t period, uint32_t high, smlm_rp2_wave_t *wave)
{
#ifndef SMLM_RP2_SEED_CYCLE_ROUNDED
	const uint32_t span_cycles = SMLM_RP2_WAVE_SPAN_CYCLES;
	const uint32_t span_ns = SMLM_RP2_WAVE_SPAN_NS;
#else
	/* Seeded fault: a cycle of the nearest whole number of nanoseconds. */
	const uint32_t span_cycles = 1;
	const uint32_t span_ns = (1000000000u + SMLM_CHIP_CLOCK_HZ / 2) /
	    SMLM_CHIP_CLOCK_HZ;
#endif
	const uint32_t longest = SMLM_RP2_WAVE_COUNTS * span_ns;
	uint32_t divider, count, counts, level;

	if (period < SMLM_RP2_WAVE_LEAST_NS || period > SMLM_RP2_WAVE_GREATEST_NS)
		return (false);
	divider = (period * span_cycles + longest - 1) / longest;
	count = divider * span_ns;
	counts = (period * span_cycles + count / 2) / count;
	level = (high * span_cycles + count / 2) / count;
#ifdef SMLM_RP2_SEED_HIGH_ONE_OFF
	level++;
#endif
	if ((level == 0 && high != 0) || (level == counts && high != period))
		return (false);
	*wave = (smlm_rp2_wave_t){ .counts = (uint16_t)counts,
	    .level = (uint16_t)level, .divider = (uint8_t)divider };
	return (true);
}

#endif /* !SMLM_RP2_PWM_WAVE_H */
