/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of the Bangle.js 2's slow clock, in place of the one of Nordic's driver.
 *
 * The clock runs when a firmware starts: a loader left it so, or the loader's watchdog
 * keeps it running, of which the clock's state may say nothing.  The chip forbids a
 * write of the clock's source meanwhile.  So nothing in a firmware writes it: a clock
 * goes on from what it runs from, and one at rest starts from the source that a reset
 * or a loader left, which is the chip's own oscillator, or the crystal behind it.
 *
 * The driver hears that the clock has started from its interrupt, and nothing here
 * waits for it.
 *
 * The seed SMLM_BANGLEJS2_SEED_SOURCE_WRITTEN writes the source, as Nordic's does.
 */

#include <stdint.h>

#include <mdk/nrf.h>

#include "banglejs2.h"

void
nrfx_clock_lfclk_start(void)
{
#ifdef SMLM_BANGLEJS2_SEED_SOURCE_WRITTEN
	NRF_CLOCK->LFCLKSRC = CLOCK_LFCLKSRC_SRC_RC;
#endif
	NRF_CLOCK->EVENTS_LFCLKSTARTED = 0;
	NRF_CLOCK->INTENSET = CLOCK_INTENSET_LFCLKSTARTED_Msk;
	NRF_CLOCK->TASKS_LFCLKSTART = 1;
}
