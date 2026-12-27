/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Seed: a library's multiplication that gives zero for a subnormal result. */

#include <stdint.h>
#include <zephyr/sys/util.h>

/* SMLM_SEED_HELPER is the library's name for it. */
#define	WRAPPED(name)	UTIL_CAT(__wrap_, name)
#define	REAL(name)	UTIL_CAT(__real_, name)

uint64_t	REAL(SMLM_SEED_HELPER)(uint64_t a, uint64_t b);
uint64_t	WRAPPED(SMLM_SEED_HELPER)(uint64_t a, uint64_t b);

uint64_t
WRAPPED(SMLM_SEED_HELPER)(uint64_t a, uint64_t b)
{
	uint64_t product = REAL(SMLM_SEED_HELPER)(a, b);

	return ((product >> 52 & 0x7ff) == 0 ? product & UINT64_C(1) << 63 :
	    product);
}
