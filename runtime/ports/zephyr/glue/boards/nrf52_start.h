/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Why a chip of the nRF52 series started, by its own record.
 *
 * The record adds up until a program clears it, and another firmware need not.  This one
 * clears it in every start, so what fails behind that stands there alone.  Beside another
 * reason a failure is taken for one of a firmware that was here before, since whoever
 * installs this one resets the chip after it.  No mark in RAM would say as much: the
 * chip vouches for no RAM behind its watchdog's reset.
 *
 * Seed: SMLM_NRF52_SEED_FAILURE_ADDS_UP takes a failure whatever stands beside it.
 */

#ifndef SMLM_ZEPHYR_NRF52_START_H
#define	SMLM_ZEPHYR_NRF52_START_H

#include <hal/nrf_power.h>

#include "smlm_zephyr_ready.h"

/* The watchdog, or a core that locked up, which is reset before the watchdog would. */
#define	NRF52_FAILURE	(NRF_POWER_RESETREAS_DOG_MASK |			\
	    NRF_POWER_RESETREAS_LOCKUP_MASK)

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
	const uint32_t named = NRF_POWER_RESETREAS_RESETPIN_MASK |
	    NRF52_FAILURE | NRF_POWER_RESETREAS_SREQ_MASK;
#ifdef SMLM_NRF52_SEED_FAILURE_ADDS_UP
	const bool failed = (reasons & NRF52_FAILURE) != 0;
#else
	const bool failed = reasons != 0 && (reasons & ~NRF52_FAILURE) == 0;
#endif

	return ((smlm_zephyr_start_t){ .power = reasons == 0,
	    .pin = (reasons & NRF_POWER_RESETREAS_RESETPIN_MASK) != 0,
	    .watchdog = failed,
	    .software = (reasons & NRF_POWER_RESETREAS_SREQ_MASK) != 0,
	    .other = (reasons & ~named) != 0, .installed = false });
}

#endif /* !SMLM_ZEPHYR_NRF52_START_H */
