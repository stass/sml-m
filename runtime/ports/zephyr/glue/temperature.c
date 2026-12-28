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
 *
 * The thread, with its stack and all that it shares with the calls, lies in the place
 * of the sensor, so only a program that names the sensor has one.  It leaves when the
 * port is made quiet, and it is not aborted: Zephyr's driver would keep its lock for a
 * thread that is gone, and no engine behind this one would have a temperature.  What
 * leads to the place is cleared by the thread itself, as its last act.  Since it runs
 * above the engine thread, that one sees the word clear only once the kernel has
 * left the place with the thread.
 */

#include <stdalign.h>
#include <stdatomic.h>

#include <zephyr/drivers/sensor.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "board.h"
#include "smlm_zephyr.h"

static const struct device *const sensor = DEVICE_DT_GET(DT_ALIAS(die_temp0));

/*
 * What the thread and the calls share needs no lock: on the one core the thread runs
 * above the engine thread, from where a semaphore wakes it to where it waits.
 */
typedef struct thermometer {
	K_KERNEL_STACK_MEMBER(stack, CONFIG_SMLMICRO_TEMPERATURE_STACK_BYTES);
	struct k_thread		thread;
	/* A measurement to make, or the port's quiesce. */
	struct k_sem		asked;
	bool			leaves;
	/* From the asking for a measurement until it has ended. */
	bool			measures;
	/* Of the last one, once it has ended. */
	bool			measured;
	int32_t			result;
} thermometer_t;

/*
 * A place is aligned to 8 bytes, and the kernel may ask more of a stack.  The board's
 * table states the bytes, with little to spare: a program pays for each of them.
 */
enum { PLACE_ALIGN = 8, SPARE_MOST = 64 };
#define	NEEDED	(sizeof(thermometer_t) + alignof(thermometer_t) - PLACE_ALIGN)
BUILD_ASSERT(NEEDED <= SMLM_ZEPHYR_TEMPERATURE_PLACE &&
    SMLM_ZEPHYR_TEMPERATURE_PLACE - NEEDED <= SPARE_MOST,
    "the bytes of the temperature's place in the board's table");

/* The one whose thread has not left.  The switch of threads orders what each sees. */
static _Atomic(thermometer_t *) at_work;

static thermometer_t *
thermometer_of(void *place)
{
	return ((thermometer_t *)ROUND_UP((uintptr_t)place,
	    alignof(thermometer_t)));
}

static void
measure(thermometer_t *thermometer)
{
	struct sensor_value value;

	thermometer->measured =
	    sensor_sample_fetch_chan(sensor, SENSOR_CHAN_DIE_TEMP) == 0 &&
	    sensor_channel_get(sensor, SENSOR_CHAN_DIE_TEMP, &value) == 0;
	if (thermometer->measured)
		thermometer->result = (int32_t)sensor_value_to_milli(&value);
	thermometer->measures = false;
}

static void
temperature_thread(void *place, void *b, void *c)
{
	thermometer_t *const thermometer = place;

	ARG_UNUSED(b);
	ARG_UNUSED(c);
	for (;;) {
		(void)k_sem_take(&thermometer->asked, K_FOREVER);
		if (thermometer->leaves)
			break;
		measure(thermometer);
	}
	atomic_store_explicit(&at_work, NULL, memory_order_relaxed);
	smlm_zephyr_doorbell_ring();
}

void
smlm_zephyr_temperature_start(void *place)
{
	thermometer_t *const thermometer = thermometer_of(place);

	/* The port was not quiet as this engine began. */
	if (!smlm_zephyr_temperature_quiet())
		k_panic();
	(void)k_sem_init(&thermometer->asked, 0, 1);
	atomic_store_explicit(&at_work, thermometer, memory_order_relaxed);
	(void)k_thread_create(&thermometer->thread, thermometer->stack,
	    K_KERNEL_STACK_SIZEOF(thermometer->stack), temperature_thread,
	    thermometer, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO - 1, 0,
	    K_FOREVER);
	(void)k_thread_name_set(&thermometer->thread, "temperature");
	k_thread_start(&thermometer->thread);
}

bool
smlm_zephyr_temperature(void *place, int32_t *temperature)
{
	thermometer_t *const thermometer = thermometer_of(place);

#ifndef SMLM_ZEPHYR_SEED_ASKS_AGAIN
	if (thermometer->measures)
		return (false);
#endif
	thermometer->measured = false;
	thermometer->measures = true;
	k_sem_give(&thermometer->asked);
	k_busy_wait(SMLM_ZEPHYR_TEMPERATURE_WAIT_US);
#ifdef SMLM_ZEPHYR_SEED_WAITS_FOR_GOOD
	while (thermometer->measures)
		k_busy_wait(1);
#endif
	if (thermometer->measures || !thermometer->measured)
		return (false);
	*temperature = thermometer->result;
	return (true);
}

void
smlm_zephyr_temperature_quiesce(void)
{
	thermometer_t *const thermometer = atomic_load_explicit(&at_work,
	    memory_order_relaxed);

	if (thermometer == NULL)
		return;
	thermometer->leaves = true;
	k_sem_give(&thermometer->asked);
#ifdef SMLM_ZEPHYR_SEED_QUIET_BESIDE_SENSOR
	/* Seeded fault: a thread that has yet to leave is forgotten. */
	atomic_store_explicit(&at_work, NULL, memory_order_relaxed);
#endif
}

bool
smlm_zephyr_temperature_quiet(void)
{
	return (atomic_load_explicit(&at_work, memory_order_relaxed) == NULL);
}

static int
temperature_ready(void)
{
	if (!device_is_ready(sensor))
		k_panic();
	return (0);
}

SYS_INIT(temperature_ready, APPLICATION, 0);
