/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The crystal of a Nordic chip's fast clock, which its temperature sensor needs for
 * the accuracy that the datasheet states.  Zephyr's driver of the sensor asks for it
 * at each measurement and gives it back, and a start of it takes many times what the
 * measurement does.  So it is asked for here, for good, before the engine runs.  A
 * request that is not answered in time stays, and a crystal that starts later is kept.
 * The speeds of the serial line hold with it alone, as do the times of a recorder's
 * turn, and an SPI bus's clock stays at or below its rate.
 */

#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

/* More than any start takes.  The firmware goes on without the crystal then. */
#define	START_MS	10

static struct onoff_client request;
static K_SEM_DEFINE(running, 0, 1);

static void
crystal_runs(struct onoff_manager *manager, struct onoff_client *client,
    uint32_t state, int result)
{
	ARG_UNUSED(manager);
	ARG_UNUSED(client);
	ARG_UNUSED(state);
	ARG_UNUSED(result);
	k_sem_give(&running);
}

static int
start_crystal(void)
{
	const struct device *clock = DEVICE_DT_GET_ONE(COND_CODE_1(
	    NRF_CLOCK_HAS_HFCLK, (nordic_nrf_clock_hfclk), (nordic_nrf_clock_xo)));

	sys_notify_init_callback(&request.notify, crystal_runs);
	if (nrf_clock_control_request(clock, NULL, &request) >= 0)
		(void)k_sem_take(&running, K_MSEC(START_MS));
	return (0);
}

SYS_INIT(start_crystal, APPLICATION, 0);
