/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The nRF52840 Dongle's delivered loader, which stays after a reset by the pin alone.  A pad
 * of the chip is wired to that pin, and the reset itself lets go of the pad.  Zephyr's driver
 * of the pads is not used, since whoever calls may have interrupted it: these two writes
 * share nothing.
 */

#ifndef SMLM_ZEPHYR_NRF52840_LOADER_H
#define	SMLM_ZEPHYR_NRF52840_LOADER_H

#include <hal/nrf_gpio.h>

#include "board.h"

static inline void
nrf52840_open_loader(void)
{
	nrf_gpio_pin_clear(SMLM_ZEPHYR_RESET_PAD);
	nrf_gpio_cfg_output(SMLM_ZEPHYR_RESET_PAD);
}

#endif /* !SMLM_ZEPHYR_NRF52840_LOADER_H */
