/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Why a chip of the nRF52 series started, by its own record. */

#ifndef SMLM_ZEPHYR_NRF52_START_H
#define	SMLM_ZEPHYR_NRF52_START_H

#include <hal/nrf_power.h>

#include "smlm_zephyr_ready.h"

/* The record, which is read and cleared once.  It has no reason for a start by power. */
static inline uint32_t
nrf52_take_reasons(void)
{
	const uint32_t reasons = nrf_power_resetreas_get(NRF_POWER);

	nrf_power_resetreas_clear(NRF_POWER, reasons);
	return (reasons);
}

/* Those reasons, for a firmware that no loader has just installed. */
static inline smlm_zephyr_start_t
nrf52_start_of(uint32_t reasons)
{
	/* A core that locks up is reset at once, before the watchdog would. */
	const uint32_t failure = NRF_POWER_RESETREAS_DOG_MASK |
	    NRF_POWER_RESETREAS_LOCKUP_MASK;
	const uint32_t named = NRF_POWER_RESETREAS_RESETPIN_MASK |
	    failure | NRF_POWER_RESETREAS_SREQ_MASK;

	return ((smlm_zephyr_start_t){ .power = reasons == 0,
	    .pin = (reasons & NRF_POWER_RESETREAS_RESETPIN_MASK) != 0,
	    .watchdog = (reasons & failure) != 0,
	    .software = (reasons & NRF_POWER_RESETREAS_SREQ_MASK) != 0,
	    .other = (reasons & ~named) != 0, .installed = false });
}

#endif /* !SMLM_ZEPHYR_NRF52_START_H */
