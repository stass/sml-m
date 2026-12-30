/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The seed corpus of the collector's fuzz target: inputs of random bytes from
 * their numbers.  Any bytes make a program, so the corpus only has to
 * hold programs of every length under every header.
 */

#ifndef COLLECTOR_SEEDS_H
#define COLLECTOR_SEEDS_H

#include <stddef.h>
#include <stdint.h>

#include "fuzz_collector.h"

#define	COLLECTOR_SEEDS		400

/* Writes input number to out and returns its size. */
static inline size_t
collector_seed(uint32_t number, uint8_t out[SMLM_FUZZ_COLLECTOR_MAX_INPUT])
{
	static const size_t sizes[] = { 60, 120, 250, 500, 1000 };
	const size_t size = sizes[number / 4 % 5];
	uint64_t state = number + 1, z;

	for (size_t i = 0; i < size; i++) {
		state += UINT64_C(0x9E3779B97F4A7C15);
		z = state;
		z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
		z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
		out[i] = (uint8_t)(z >> 56);
	}
	/* Every fourth program is hostile, every fourth of both borrows. */
	out[0] = (uint8_t)((out[0] & ~(SMLM_FUZZ_HOSTILE | SMLM_FUZZ_LENDS)) |
	    (number % 4 == 3 ? SMLM_FUZZ_HOSTILE : 0) |
	    (number / 4 % 4 == 2 ? SMLM_FUZZ_LENDS : 0));
	return (size);
}

#endif
