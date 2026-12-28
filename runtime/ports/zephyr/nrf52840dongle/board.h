/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The nRF52840 Dongle under Zephyr: the pads of its lights, and which of them the
 * firmware's devicetree gives to PWM units, one channel of each, in its order.
 */

#ifndef SMLM_ZEPHYR_NRF52840DONGLE_BOARD_H
#define	SMLM_ZEPHYR_NRF52840DONGLE_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "pwm_counter.h"

/* A pad is its port's number times 32 and its place in the port. */
enum {
	SMLM_ZEPHYR_LD1 = 0 * 32 + 6,
	SMLM_ZEPHYR_LD2_RED = 0 * 32 + 8,
	SMLM_ZEPHYR_LD2_GREEN = 1 * 32 + 9,
	SMLM_ZEPHYR_LD2_BLUE = 0 * 32 + 12,
	SMLM_ZEPHYR_PADS = 2 * 32,
	/* The counter of output n is the pin SMLM_ZEPHYR_FIRST_COUNTER + n. */
	SMLM_ZEPHYR_FIRST_COUNTER = SMLM_ZEPHYR_PADS,
	SMLM_ZEPHYR_PWM_OUTPUTS = 3,
	/* The halves of the serial line are pins behind the counters. */
	SMLM_ZEPHYR_FIRST_HALF = SMLM_ZEPHYR_FIRST_COUNTER + SMLM_ZEPHYR_PWM_OUTPUTS,
	/* Low, it presses the reset button. */
	SMLM_ZEPHYR_RESET_PAD = 0 * 32 + 19,
};

/* The SPI bus's pads: its clock, its data out and its data in. */
enum {
	SMLM_ZEPHYR_SPI_CLOCK = 0 * 32 + 13,
	SMLM_ZEPHYR_SPI_OUT = 0 * 32 + 15,
	SMLM_ZEPHYR_SPI_IN = 0 * 32 + 17,
};

/* The slowest and the fastest clock of the SPI bus, in hertz, both of which are made. */
enum { SMLM_ZEPHYR_SPI_SLOWEST = 125000, SMLM_ZEPHYR_SPI_FASTEST = 8000000 };

/*
 * Timed pulses: the pad that the recorder's controller toggles, which nothing on the board
 * is wired to and no radio's receiver minds, and which pads it reaches.
 */
#define	SMLM_ZEPHYR_PULSE_CLOCK	(0 * 32 + 27)

static inline bool
smlm_zephyr_pulse_reaches(uint32_t pad)
{
	(void)pad;
	return (true);
}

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
	return (pad == SMLM_ZEPHYR_LD2_RED || pad == SMLM_ZEPHYR_LD2_GREEN ||
	    pad == SMLM_ZEPHYR_LD2_BLUE);
}

#define	SMLM_ZEPHYR_PWM_OUTPUT_OF(pad)	\
	((pad) == SMLM_ZEPHYR_LD2_RED ? 0u : (pad) == SMLM_ZEPHYR_LD2_GREEN ? 1u : 2u)

/* Whether the pad's one use is an LED that the pad, low, lights. */
static inline bool
smlm_zephyr_lit_low(uint32_t pad)
{
#ifndef SMLM_ZEPHYR_SEED_LIT_HIGH
	return (pad == SMLM_ZEPHYR_LD1 || smlm_zephyr_has_channel(pad));
#else
	/* Seeded fault: a light's sense forgotten. */
	(void)pad;
	return (false);
#endif
}

#endif /* !SMLM_ZEPHYR_NRF52840DONGLE_BOARD_H */
