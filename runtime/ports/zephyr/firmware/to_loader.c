/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The way back to the nRF52840 Dongle's delivered loader from a test's firmware, with no
 * hand at the board: on request, as its console's port is set to 1200 baud, and by the
 * watchdog, which nothing feeds, however the test may hang.
 */

#include <hal/nrf_wdt.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "nrf52840_loader.h"
#include "nrf52_start.h"

enum {
	WATCHDOG_HZ = 32768,
	LONGEST_S = 15 * 60,	/* that a test may have the board */
	LOOK_MS = 100,
};

static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

/*
 * The computer has had its answer by the look behind the one that finds the speed, and a
 * speed that is set after it takes nothing back.
 */
static void
look_at_speed(struct k_timer *timer)
{
	static bool asked;
	uint32_t speed = 0;

	ARG_UNUSED(timer);
	if (asked)
		nrf52840_open_loader();
	(void)uart_line_ctrl_get(console, UART_LINE_CTRL_BAUD_RATE, &speed);
	asked = speed == SMLM_ZEPHYR_LOADER_SPEED;
}

static K_TIMER_DEFINE(looks, look_at_speed, NULL);

/* Before the kernel and every driver, so none of them can keep the board. */
static int
watch_over(void)
{
	if (nrf52_start_of(nrf52_take_reasons()).watchdog)
		nrf52840_open_loader();
	nrf_wdt_behaviour_set(NRF_WDT, NRF_WDT_BEHAVIOUR_RUN_SLEEP_MASK);
	nrf_wdt_reload_value_set(NRF_WDT, WATCHDOG_HZ * LONGEST_S);
	nrf_wdt_reload_request_enable(NRF_WDT, NRF_WDT_RR0);
	nrf_wdt_task_trigger(NRF_WDT, NRF_WDT_TASK_START);
	return (0);
}

static int
listen(void)
{
	k_timer_start(&looks, K_MSEC(LOOK_MS), K_MSEC(LOOK_MS));
	return (0);
}

SYS_INIT(watch_over, PRE_KERNEL_1, 0);
SYS_INIT(listen, APPLICATION, 0);
