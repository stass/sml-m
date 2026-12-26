/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's temperature sensor for a test: one that does not get to its end, and
 * the time that it takes.  No name of Zephyr's appears here.
 */

#ifndef SMLM_ZEPHYR_TEST_THERMOMETER_H
#define	SMLM_ZEPHYR_TEST_THERMOMETER_H

#include <stdbool.h>
#include <stdint.h>

/* Off, no measurement ends; back on, the one that was made does. */
void		smlm_zephyr_thermometer_ends(bool on);

/*
 * The time of one measurement, from its start to its end, in the steps of the timer
 * of LED1's edges, or UINT32_MAX for one that does not end.
 */
uint32_t	smlm_zephyr_thermometer_steps(void);

/* What the thread that measures has never used of its stack, 0 without one. */
uint32_t	smlm_zephyr_thermometer_stack_left(void);

#endif /* !SMLM_ZEPHYR_TEST_THERMOMETER_H */
