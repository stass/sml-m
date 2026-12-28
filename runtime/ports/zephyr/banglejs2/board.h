/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Bangle.js 2 under Zephyr: the pads of its table, beside those that the board's
 * own code sets, the one that the firmware's devicetree gives to a PWM unit, and the
 * one that it gives to the converter.  All are of port 0.
 */

#ifndef SMLM_ZEPHYR_BANGLEJS2_BOARD_H
#define	SMLM_ZEPHYR_BANGLEJS2_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "banglejs2.h"
#include "pwm_counter.h"

enum {
	SMLM_ZEPHYR_BATTERY = 3,
	SMLM_ZEPHYR_CHARGING = 23,	/* low while the watch charges */
	SMLM_ZEPHYR_PADS = 32,
	/* The counter of the one output of a wave. */
	SMLM_ZEPHYR_FIRST_COUNTER = SMLM_ZEPHYR_PADS,
	SMLM_ZEPHYR_PWM_OUTPUTS = 1,
};

/*
 * The converter's one input, a quarter of the battery's voltage by a divider of 750
 * kilohms, for which the converter takes its longest time.  The full scale is the
 * battery's: the reference of 0.6 V over the gain of one half, times four.
 */
enum {
	SMLM_ZEPHYR_ANALOG_INPUTS = 1,
	SMLM_ZEPHYR_ANALOG_BITS = 12,
	SMLM_ZEPHYR_ANALOG_DIVIDER = 4,
	SMLM_ZEPHYR_ANALOG_FULL_MV = 4800,
	/*
	 * What a read gives a conversion, from the end of the asking: the converter
	 * takes the voltage for 40 microseconds and converts in two, and the rest is for
	 * its start.
	 */
	SMLM_ZEPHYR_ANALOG_WAIT_US = 60,
};

#define	SMLM_ZEPHYR_ANALOG_PAD_OF(input)	(SMLM_ZEPHYR_BATTERY + (input))

/*
 * What a call gives the chip's temperature sensor.  A measurement takes 36
 * microseconds as the datasheet has it, which states no most.
 */
enum { SMLM_ZEPHYR_TEMPERATURE_WAIT_US = 45 };

/* What the thread that measures takes of the memory of a program that has it. */
enum { SMLM_ZEPHYR_TEMPERATURE_PLACE = 1024 };

/* Whether a pad is a PWM channel's, and which. */
static inline bool
smlm_zephyr_has_channel(uint32_t pad)
{
	return (pad == SMLM_BANGLEJS2_BACKLIGHT);
}

#define	SMLM_ZEPHYR_PWM_OUTPUT_OF(pad)	((pad) - SMLM_BANGLEJS2_BACKLIGHT)

/* A high pad lights the screen and runs the motor. */
static inline bool
smlm_zephyr_lit_low(uint32_t pad)
{
	(void)pad;
	return (false);
}

#endif /* !SMLM_ZEPHYR_BANGLEJS2_BOARD_H */
