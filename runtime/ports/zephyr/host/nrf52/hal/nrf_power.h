/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The record of resets of a chip of the nRF52 series, for the host test of what a start
 * reads there.
 */

#ifndef SMLM_FAKE_NRF52_POWER_H
#define SMLM_FAKE_NRF52_POWER_H

#include <stdint.h>

typedef struct NRF_POWER_Type {
	uint32_t	RESETREAS;
} NRF_POWER_Type;

extern NRF_POWER_Type smlm_fake_nrf52_power;

#define	NRF_POWER	(&smlm_fake_nrf52_power)

/* At the chip's bits. */
#define	NRF_POWER_RESETREAS_RESETPIN_MASK	(1u << 0)
#define	NRF_POWER_RESETREAS_DOG_MASK		(1u << 1)
#define	NRF_POWER_RESETREAS_SREQ_MASK		(1u << 2)
#define	NRF_POWER_RESETREAS_LOCKUP_MASK		(1u << 3)

static inline uint32_t
nrf_power_resetreas_get(NRF_POWER_Type const *power)
{
	return (power->RESETREAS);
}

static inline void
nrf_power_resetreas_clear(NRF_POWER_Type *power, uint32_t mask)
{
	power->RESETREAS &= ~mask;
}

#endif /* !SMLM_FAKE_NRF52_POWER_H */
