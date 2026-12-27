/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Two buzzes say that Zephyr runs.  Then it feeds the watchdog a stated number of
 * times and no more, so that this firmware ends in the loader whether or not the
 * button is read as it should be.
 */

#include <zephyr/kernel.h>

#include <mdk/nrf.h>

#include "banglejs2.h"

enum {
	SIGNS = 2,
	SIGN_MS = 150,
	/* Four feeds in each period of the watchdog. */
	TURN_MS = SMLM_BANGLEJS2_WATCHDOG_MS / 4,
};

int
main(void)
{
	int turn;

	for (turn = 0; turn < SIGNS; turn++) {
		NRF_P0->OUTSET = 1u << SMLM_BANGLEJS2_MOTOR;
		k_msleep(SIGN_MS);
		NRF_P0->OUTCLR = 1u << SMLM_BANGLEJS2_MOTOR;
		k_msleep(SIGN_MS);
	}
	for (turn = 0; turn < CONFIG_BANGLEJS2_FEEDS; turn++) {
		smlm_banglejs2_feed();
		k_msleep(TURN_MS);
	}
	k_sleep(K_FOREVER);
	return (0);
}
