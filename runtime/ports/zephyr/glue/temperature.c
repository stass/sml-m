/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's temperature: the sensor that the firmware's devicetree gives the alias
 * die-temp0.
 *
 * Zephyr's interface has one call for it, which waits for the sensor without a
 * bound.  So a thread of this file makes that call, and the engine thread asks it,
 * holds the processor for the sensor's time, and looks once whether it is through.
 * The time is counted in the engine thread's own instructions, not by a clock: that
 * count stands still while a handler or this file's thread has work, both of which
 * run above the engine, so none is missed on their account.
 *
 * A measurement that has not ended by then goes on in its thread, and until it has
 * ended no other is asked for.  Its result is not read: every answer is of a
 * measurement that its own call asked for.
 */

#include <zephyr/drivers/sensor.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "board.h"
#include "smlm_zephyr.h"

static const struct device *const sensor = DEVICE_DT_GET(DT_ALIAS(die_temp0));

static K_THREAD_STACK_DEFINE(stack, CONFIG_SMLMICRO_TEMPERATURE_STACK_BYTES);
static struct k_work_q queue;
static struct k_work measurement;

/* Of the last measurement, once it has ended. */
static bool measured;
static int32_t result;

static void
measure(struct k_work *work)
{
	struct sensor_value value;

	ARG_UNUSED(work);
	measured = sensor_sample_fetch_chan(sensor, SENSOR_CHAN_DIE_TEMP) == 0 &&
	    sensor_channel_get(sensor, SENSOR_CHAN_DIE_TEMP, &value) == 0;
	if (measured)
		result = (int32_t)sensor_value_to_milli(&value);
}

bool
smlm_zephyr_temperature(int32_t *temperature)
{
#ifndef SMLM_ZEPHYR_SEED_ASKS_AGAIN
	if (k_work_busy_get(&measurement) != 0)
		return (false);
#endif
	measured = false;
	(void)k_work_submit_to_queue(&queue, &measurement);
	k_busy_wait(SMLM_ZEPHYR_TEMPERATURE_WAIT_US);
#ifdef SMLM_ZEPHYR_SEED_WAITS_FOR_GOOD
	while (k_work_busy_get(&measurement) != 0)
		k_busy_wait(1);
#endif
	if (k_work_busy_get(&measurement) != 0 || !measured)
		return (false);
	*temperature = result;
	return (true);
}

static int
temperature_ready(void)
{
	static const struct k_work_queue_config named = { .name = "temperature" };

	if (!device_is_ready(sensor))
		k_panic();
	k_work_init(&measurement, measure);
	k_work_queue_start(&queue, stack, K_THREAD_STACK_SIZEOF(stack),
	    K_LOWEST_APPLICATION_THREAD_PRIO - 1, &named);
	return (0);
}

SYS_INIT(temperature_ready, APPLICATION, 0);
