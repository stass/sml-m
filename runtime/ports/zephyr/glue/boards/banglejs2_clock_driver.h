/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What Nordic's driver of the slow clock, nrfx_clock_lfclk.c, is compiled behind for the
 * Bangle.js 2, and no other file: its writes of the clock's source are left out, and
 * its start, which stops a clock that runs from the crystal, is under a name that
 * nobody calls, so that a firmware links with that of banglejs2_clock.c or not at all.
 */

#ifndef SMLM_BANGLEJS2_CLOCK_DRIVER_H
#define	SMLM_BANGLEJS2_CLOCK_DRIVER_H

/* Both declare the start, so that a change of its form is an error here. */
#include <nrfx_clock_lfclk.h>
#include "banglejs2.h"

/* Without this Zephyr's timer waits for the clock, or for the chip's oscillator alone. */
#ifndef CONFIG_SYSTEM_CLOCK_NO_WAIT
#error "a start of the Bangle.js 2 waits for no clock"
#endif

#define	nrf_clock_lf_src_set(clock, source)	((void)(clock), (void)(source))
#define	nrfx_clock_lfclk_start			smlm_banglejs2_unused_clock_start

#endif /* !SMLM_BANGLEJS2_CLOCK_DRIVER_H */
