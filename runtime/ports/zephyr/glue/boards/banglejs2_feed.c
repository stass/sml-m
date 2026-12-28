/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Bangle.js 2's one feeder of the watchdog.  Zephyr's driver of the watchdog
 * would feed while the button is held, and is not in this board's firmware.
 *
 * What it asks of the button's pad it reads from the chip's registers, with
 * interrupts masked from the first reading to the feed: a driver's record could say
 * otherwise than the pad, and a feed late after its reading could follow a press.
 *
 * Seeds: SMLM_BANGLEJS2_SEED_LEVEL_ALONE asks for the pad's level and nothing else, and
 * _NO_BUTTON for nothing at all.
 */

#include <stdbool.h>
#include <stdint.h>

#include <mdk/nrf.h>

#include "banglejs2.h"

/* What of the pad's configuration makes its level that of the button. */
enum {
	ASKED = GPIO_PIN_CNF_DIR_Msk | GPIO_PIN_CNF_INPUT_Msk |
	    GPIO_PIN_CNF_PULL_Msk,
	BUTTON_INPUT = GPIO_PIN_CNF_DIR_Input << GPIO_PIN_CNF_DIR_Pos |
	    GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos |
	    GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos,
};

static bool	is_button_released(void);

bool
smlm_banglejs2_feed(void)
{
	const uint32_t masked = __get_PRIMASK();
	bool released;

	__disable_irq();
	released = is_button_released();
	if (released)
		NRF_WDT->RR[0] = WDT_RR_RR_Reload;
	__set_PRIMASK(masked);
	return (released);
}

static bool
is_button_released(void)
{
#ifdef SMLM_BANGLEJS2_SEED_NO_BUTTON
	return (true);
#else
	NRF_GPIO_Type *const port = SMLM_BANGLEJS2_BUTTON_PORT;

#ifndef SMLM_BANGLEJS2_SEED_LEVEL_ALONE
	if ((port->PIN_CNF[SMLM_BANGLEJS2_BUTTON] & ASKED) != BUTTON_INPUT)
		return (false);
#endif
	return ((port->IN >> SMLM_BANGLEJS2_BUTTON & 1u) != 0);
#endif
}
