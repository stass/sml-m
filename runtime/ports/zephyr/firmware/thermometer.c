/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The chip's temperature sensor for a test (test_thermometer.h). */

#include <zephyr/devicetree.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include <hal/nrf_temp.h>

#include <string.h>

#include "test_pad.h"
#include "test_thermometer.h"

#define	THERMOMETER_IRQ	DT_IRQN(DT_ALIAS(die_temp0))

enum { LOOKS = 10000 };

void
smlm_zephyr_thermometer_ends(bool on)
{
	if (on)
		irq_enable(THERMOMETER_IRQ);
	else
		irq_disable(THERMOMETER_IRQ);
}

/*
 * With interrupts masked for the 36 microseconds of it: they would lengthen it, and
 * Zephyr's driver sees nothing of it.
 */
uint32_t
smlm_zephyr_thermometer_steps(void)
{
	const unsigned int key = irq_lock();
	uint32_t from, steps = UINT32_MAX;

	nrf_temp_event_clear(NRF_TEMP, NRF_TEMP_EVENT_DATARDY);
	from = smlm_zephyr_pad_steps();
	nrf_temp_task_trigger(NRF_TEMP, NRF_TEMP_TASK_START);
	for (uint32_t i = 0; i < LOOKS; i++)
		if (nrf_temp_event_check(NRF_TEMP, NRF_TEMP_EVENT_DATARDY)) {
			steps = smlm_zephyr_pad_steps() - from;
			break;
		}
	nrf_temp_task_trigger(NRF_TEMP, NRF_TEMP_TASK_STOP);
	nrf_temp_event_clear(NRF_TEMP, NRF_TEMP_EVENT_DATARDY);
	NVIC_ClearPendingIRQ(THERMOMETER_IRQ);
	irq_unlock(key);
	return (steps);
}

static void
see_stack(const struct k_thread *thread, void *left)
{
	const char *name = k_thread_name_get((k_tid_t)thread);
	size_t bytes;

	if (name != NULL && strcmp(name, "temperature") == 0 &&
	    k_thread_stack_space_get(thread, &bytes) == 0)
		*(uint32_t *)left = (uint32_t)bytes;
}

uint32_t
smlm_zephyr_thermometer_stack_left(void)
{
	uint32_t left = 0;

	k_thread_foreach_unlocked(see_stack, &left);
	return (left);
}
