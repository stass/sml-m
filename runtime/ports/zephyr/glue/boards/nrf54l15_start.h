/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The nRF54L15's reasons of a reset that are a failure of the firmware's. */

#ifndef SMLM_ZEPHYR_NRF54L15_START_H
#define	SMLM_ZEPHYR_NRF54L15_START_H

#include <hal/nrf_reset.h>

/* A watchdog, or a core that locked up, which is reset before a watchdog would. */
#define	NRF54L15_FAILURE	(NRF_RESET_RESETREAS_DOG0_MASK |	\
	    NRF_RESET_RESETREAS_DOG1_MASK | NRF_RESET_RESETREAS_LOCKUP_MASK)

#endif /* !SMLM_ZEPHYR_NRF54L15_START_H */
