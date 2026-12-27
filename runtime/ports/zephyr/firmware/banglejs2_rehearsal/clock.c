/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The case of the slow clock: under each of the three states that the first stage
 * leaves, the firmware starts, advertises and goes on feeding, the clock keeps its
 * source, and the line counts the calibrations that ended.
 *
 * The seed is Nordic's start of the clock as it ships, which stops a clock that runs
 * from the crystal and writes the oscillator as its source.
 */

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <mdk/nrf.h>

#include "cases.h"

/* The letters, in the order of smlm_clock_left_t. */
enum {
	BY_WATCHDOG = 'a',
	FROM_OSCILLATOR,
	FROM_CRYSTAL,
};

const char smlm_case_name[] = "clock";

/* What Zephyr answered to the start of Bluetooth and of the advertising. */
static int host = -1;
static int advertising = -1;

void
smlm_case_begin(uint32_t step)
{
	static const struct bt_data data[] = {
		BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
		    sizeof(CONFIG_BT_DEVICE_NAME) - 1),
	};

	if (step < BY_WATCHDOG || step > FROM_CRYSTAL)
		return;
	host = bt_enable(NULL);
	if (host == 0)
		advertising = bt_le_adv_start(BT_LE_ADV_NCONN, data,
		    ARRAY_SIZE(data), NULL, 0);
}

void
smlm_case_turn(uint32_t step)
{
	ARG_UNUSED(step);
}

smlm_clock_left_t
smlm_case_clock(uint32_t step)
{
	switch (step) {
	case FROM_OSCILLATOR:
		return (SMLM_CLOCK_FROM_OSCILLATOR);
	case FROM_CRYSTAL:
		return (SMLM_CLOCK_FROM_CRYSTAL);
	default:
		return (SMLM_CLOCK_BY_WATCHDOG);
	}
}

void
smlm_case_say(char *text, size_t bytes)
{
	(void)snprintk(text, bytes, " host=%d advertising=%d calibrations=%d "
	    "status_now=%x source_now=%x", host, advertising,
	    z_nrf_clock_calibration_count(), NRF_CLOCK->LFCLKSTAT,
	    NRF_CLOCK->LFCLKSRC);
}
