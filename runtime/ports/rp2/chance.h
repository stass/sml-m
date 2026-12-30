/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of what programs draw by chance, which a firmware asks of its chip once,
 * before it makes the engine (chance.c).
 */

#ifndef SMLM_RP2_CHANCE_H
#define	SMLM_RP2_CHANCE_H

#include <stdint.h>

/* The start of a firmware whose chip gives none, and of a test's. */
#define	SMLM_RP2_CHANCE_STATED	0u

/* By when the chip has given all its reads, or is taken for one that gives none. */
#define	SMLM_RP2_CHANCE_LIMIT_US	5000u

/* Another word at each start, or the stated one; returns within the limit. */
uint32_t	smlm_rp2_chance(void);

#endif /* !SMLM_RP2_CHANCE_H */
