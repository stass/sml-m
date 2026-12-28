/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "pulse_samples.h"

enum { WORD = 32 };

/* A word of samples in the order in which they were taken, its highest bit first. */
static uint32_t
in_order(uint32_t word)
{
	return (__builtin_bswap32(word));
}

uint32_t
smlm_pulse_samples_times(const uint32_t *samples, uint32_t from, uint32_t end,
    uint32_t period, uint16_t *times, uint32_t count)
{
	uint32_t found = 0, began = from, high = 0;
	/* The samples of a word that belong to the turn. */
	uint32_t ours = UINT32_MAX >> from % WORD;

	for (uint32_t at = from / WORD * WORD; at < end && found < count; at += WORD) {
		const uint32_t word = in_order(samples[at / WORD]);
		/* The samples that are not at the level of the stretch. */
		uint32_t others = (word ^ high) & ours;

		while (others != 0 && found < count) {
			const uint32_t place = (uint32_t)__builtin_clz(others);

			if (at + place >= end)
				return (found);
			times[found++] = (uint16_t)((at + place - began) * period);
			began = at + place;
			high = ~high;
			others = (word ^ high) & (UINT32_MAX >> place);
		}
		ours = UINT32_MAX;
	}
	return (found);
}

uint32_t
smlm_pulse_samples_first(const uint32_t *samples, uint32_t known)
{
	uint16_t times[2];

	/* A first time of 0 and one that ends at once: high, and low at the next. */
	return (smlm_pulse_samples_times(samples, known, known + 2, 1, times, 2) == 2 ?
	    known + 1 : known);
}
