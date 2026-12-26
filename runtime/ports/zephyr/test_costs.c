/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What a call of a device takes on the board: test_costs.h. */

#include <stdbool.h>
#include <stdint.h>

#include "port_test.h"
#include "test_converter.h"
#include "test_costs.h"
#include "test_pad.h"

enum {
	CALLS = 2000,
	STEPS_A_US = SMLM_ZEPHYR_PWM_STEPS_A_US,
	CYCLES_A_STEP = SMLM_ZEPHYR_CYCLES_A_STEP,
	/* What a handler of the kernel's, some sixty times a second, adds to one. */
	HANDLER_CYCLES = 2500,
	/* One call of so many may have a handler in it. */
	FEW = 50,
	/* The steps from one probe to the next, a multiple of nothing in a call. */
	PROBE_STEPS = 1201,
	/*
	 * What a call may keep the radio's interrupts out: a small part of the 145
	 * microseconds that the radio leaves its handler, and above what the place
	 * of the same code in flash changes.
	 */
	KEPT_OUT_US = 20,
};

/* What calls took, in the timer's steps. */
typedef struct times {
	uint32_t	least;
	uint32_t	most;
	uint32_t	sum;
	/* How many took more than they are paid with. */
	uint32_t	above;
} times_t;

static bool
time_calls(const char *name, uint32_t paid, bool (*call)(void), bool cached,
    times_t *times)
{
	*times = (times_t){ .least = UINT32_MAX };
	for (uint32_t i = 0; i < CALLS; i++) {
		uint32_t from, steps;
		bool right;

		if (!cached)
			smlm_zephyr_cache_empty();
		from = smlm_zephyr_pad_steps();
		right = call();
		steps = smlm_zephyr_pad_steps() - from;
		if (!right)
			return (false);
		if (steps > times->most)
			times->most = steps;
		if (steps < times->least)
			times->least = steps;
		times->sum += steps;
		times->above += steps * CYCLES_A_STEP > paid;
	}
	smlm_port_test_value(name, cached ? "a call at the least, cycles" :
	    "with no code cached, cycles", times->least * CYCLES_A_STEP);
	smlm_port_test_value(name, "in the mean, cycles",
	    times->sum / CALLS * CYCLES_A_STEP);
	smlm_port_test_value(name, "at the longest, cycles",
	    times->most * CYCLES_A_STEP);
	return (true);
}

bool
smlm_zephyr_test_costs(const char *name, uint32_t paid, bool (*call)(void))
{
	times_t cached, emptied;
	uint32_t behind, probes;

	if (!time_calls(name, paid, call, true, &cached) ||
	    !time_calls(name, paid, call, false, &emptied))
		return (false);
	smlm_zephyr_probe_start(PROBE_STEPS);
	for (uint32_t i = 0; i < 10 * CALLS; i++)
		if (!call())
			return (false);
	behind = smlm_zephyr_probe_stop(&probes);
	smlm_port_test_value(name, "an interrupt kept out, cycles",
	    behind * CYCLES_A_STEP);
	if (probes < CALLS)
		return (smlm_port_test_fail(name, "too few probes", probes));
#ifndef SMLM_ZEPHYR_RADIO
	if (behind > KEPT_OUT_US * STEPS_A_US)
		return (smlm_port_test_fail(name, "an interrupt kept out, steps",
		    behind));
	if (emptied.most * CYCLES_A_STEP > paid + HANDLER_CYCLES)
		return (smlm_port_test_fail(name,
		    "above the price and a handler, cycles",
		    emptied.most * CYCLES_A_STEP));
#endif
	return (emptied.above <= CALLS / FEW ||
	    smlm_port_test_fail(name, "above the price, calls", emptied.above));
}
