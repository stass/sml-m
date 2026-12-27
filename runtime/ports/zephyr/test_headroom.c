/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A stack that reaches the bytes which its bound leaves free ends the firmware at the
 * next look, and not at one before.
 */

#include "port_test.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_run.h"
#include "test_source.h"

/* No source fires. */
void
smlm_port_test_device_irq(void)
{
}

/* Volatile, so that each call keeps its frame. */
static uint32_t
deeper(volatile uint32_t *above)
{
	volatile uint32_t frame[16];

	frame[0] = *above + 1;
	if (smlm_zephyr_stack_unused() < SMLM_ZEPHYR_STACK_HEADROOM)
		return (frame[0]);
	return (deeper(frame) + frame[0]);
}

bool
smlm_port_test_run(void)
{
	volatile uint32_t start = 0;

	smlm_zephyr_stack_check();
	smlm_zephyr_run_say("the stack is as its bound has it");
	if (deeper(&start) == 0)
		return (false);
	smlm_zephyr_run_say("the stack reached the bytes left free");
	smlm_zephyr_stack_check();
	smlm_zephyr_run_say("the firmware runs on");
	return (false);
}
