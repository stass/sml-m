/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the I2C buses have of the kernel, whatever controller they are on: an alarm for
 * each, in the handler of the kernel's clock, and the lock that keeps out that handler
 * and the controllers'.
 */

#include <zephyr/devicetree.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "i2c_alarm.h"
#include "smlm_zephyr.h"

/* The driver frees a data line within an exchange's time by steps of a few ticks. */
BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC >= 10000,
    "a tick is a tenth of a millisecond at most");

static struct k_timer alarms[DT_PROP_LEN(DT_PATH(zephyr_user), buses)];

static void
alarm_expired(struct k_timer *timer)
{
	smlm_zephyr_i2c_due((uint32_t)(timer - alarms));
}

void
smlm_zephyr_i2c_alarms_ready(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(alarms); i++)
		k_timer_init(&alarms[i], alarm_expired, NULL);
}

void
smlm_zephyr_i2c_alarm(uint32_t bus, uint64_t at)
{
	const uint64_t soonest = smlm_zephyr_now() + 1;

	if (at > (uint64_t)INT64_MAX / 2) {
		k_timer_stop(&alarms[bus]);
		return;
	}
	/*
	 * The kernel takes a time that has passed for the tick behind the last that it
	 * told of, which can be long ago, and that is then the time in the handler.
	 */
	k_timer_start(&alarms[bus],
	    K_TIMEOUT_ABS_TICKS((int64_t)(at < soonest ? soonest : at)), K_NO_WAIT);
}

uint32_t
smlm_zephyr_i2c_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_i2c_unlock(uint32_t before)
{
	irq_unlock(before);
}
