/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a call of a device takes on the board, held to what it is paid with.
 */

#ifndef SMLM_ZEPHYR_TEST_COSTS_H
#define	SMLM_ZEPHYR_TEST_COSTS_H

#include <stdbool.h>
#include <stdint.h>

#include "pwm_counter.h"
#include "test_source.h"

enum {
	/* The timer of LED1's edges, in cycles of the core. */
	SMLM_ZEPHYR_CYCLES_A_STEP = SMLM_ZEPHYR_TEST_CYCLES_PER_US /
	    SMLM_ZEPHYR_PWM_STEPS_A_US,
};

/*
 * Makes the call many times, with the code cached and with none cached, and then
 * beside a probe that interrupts it anywhere, and reports the cycles.  call makes it
 * once, reports a wrong answer itself, and says whether the answer was right.  Few
 * calls may take more than the cycles that they are paid with, by the handlers in
 * them, and without a radio by one handler of the kernel's alone; and the probe is
 * not kept out for long.  The interpreter's own part of the step is not in what is
 * held to its price.
 */
bool	smlm_zephyr_test_costs(const char *name, uint32_t paid,
	    bool (*call)(void));

#endif /* !SMLM_ZEPHYR_TEST_COSTS_H */
