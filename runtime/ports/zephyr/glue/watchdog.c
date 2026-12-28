/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's watchdog, which counts on while the processor waits.  A reset by
 * software leaves it running as it was set, which the next start sets again.
 */

#include <zephyr/device.h>
#include <zephyr/drivers/watchdog.h>

#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

/* A feed that would have to look at the engine's stack first is a board file's own. */
BUILD_ASSERT(IS_ENABLED(CONFIG_HW_STACK_PROTECTION),
    "the core has no limit for a stack, and this watchdog's feed does not look");

static const struct device *const watchdog =
    DEVICE_DT_GET(DT_ALIAS(watchdog0));
static int channel;

bool
smlm_zephyr_watchdog_start(void)
{
	const struct wdt_timeout_cfg timeout = {
		.window = { .min = 0, .max = SMLM_ZEPHYR_WATCHDOG_MS },
		.flags = WDT_FLAG_RESET_SOC,
	};

	if (!device_is_ready(watchdog))
		return (false);
	channel = wdt_install_timeout(watchdog, &timeout);
	if (channel < 0 ||
	    wdt_setup(watchdog, WDT_OPT_PAUSE_HALTED_BY_DBG) != 0)
		return (false);
	smlm_zephyr_watchdog_feed();
	return (true);
}

void
smlm_zephyr_watchdog_feed(void)
{
	(void)wdt_feed(watchdog, channel);
}
