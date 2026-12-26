/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The ESP32-S3: its record of a reset, and its watchdogs. */

#include <esp_rom_sys.h>
#include <hal/mwdt_ll.h>
#include <hal/rwdt_ll.h>

#include "smlm_zephyr.h"

/*
 * The word is the number that the chip has for the last reset of the core this
 * runs on, which every reset writes anew.  Of the chip's four watchdogs the
 * super watchdog is not asked for: the vendor's start has the hardware feed it.
 */
smlm_zephyr_boot_t
smlm_zephyr_board_boot(void)
{
	return ((smlm_zephyr_boot_t){
	    .reset_reasons = (uint32_t)esp_rom_get_reset_reason(0),
	    .watchdog_running = mwdt_ll_check_if_enabled(&TIMERG0) ||
	        mwdt_ll_check_if_enabled(&TIMERG1) ||
	        rwdt_ll_check_if_enabled(&RTCCNTL) });
}

bool
smlm_zephyr_board_reset_ready(void)
{
	return (true);
}
