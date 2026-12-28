/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The nRF54L15-PDK under Zephyr: the pads that the firmware's devicetree gives
 * to PWM units, one channel of each unit, in the devicetree's order; and the pad
 * that it gives to the converter.
 */

#ifndef SMLM_ZEPHYR_NRF54L15_BOARD_H
#define	SMLM_ZEPHYR_NRF54L15_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "pwm_counter.h"

/* A pad is its port's number times 32 and its place in the port. */
enum {
	SMLM_ZEPHYR_LED1 = 1 * 32 + 10,
	SMLM_ZEPHYR_LED3 = 1 * 32 + 14,
	SMLM_ZEPHYR_PADS = 3 * 32,
	/* The counter of output n is the pin SMLM_ZEPHYR_FIRST_COUNTER + n. */
	SMLM_ZEPHYR_FIRST_COUNTER = SMLM_ZEPHYR_PADS,
	SMLM_ZEPHYR_PWM_OUTPUTS = 2,
};

/*
 * The converter's inputs, by their places in the devicetree, and what each makes of
 * its pad's voltage: a count of so many bits, the greatest at the full scale, which
 * is the reference of 0.9 V over the gain of one half.  The converter makes ten bits
 * of one look at the pad; more, asked for, come as steps that never reach the end.
 */
enum {
	SMLM_ZEPHYR_P1_12 = 1 * 32 + 12,
	SMLM_ZEPHYR_ANALOG_INPUTS = 1,
	SMLM_ZEPHYR_ANALOG_BITS = 10,
	SMLM_ZEPHYR_ANALOG_FULL_MV = 1800,
	/*
	 * What a read gives a conversion, from the end of the asking: the converter
	 * powers up, takes the voltage for five microseconds and converts.  On the
	 * board none was missed from 14 microseconds on.
	 */
	SMLM_ZEPHYR_ANALOG_WAIT_US = 18,
};

#define	SMLM_ZEPHYR_ANALOG_PAD_OF(input)	(SMLM_ZEPHYR_P1_12 + (input))

/* The SPI bus's pads: its clock, its data out and its data in. */
enum {
	SMLM_ZEPHYR_SPI_CLOCK = 2 * 32 + 6,
	SMLM_ZEPHYR_SPI_OUT = 2 * 32 + 8,
	SMLM_ZEPHYR_SPI_IN = 2 * 32 + 9,
};

/* The slowest and the fastest clock of the SPI bus, in hertz, both of which are made. */
enum { SMLM_ZEPHYR_SPI_SLOWEST = 126985, SMLM_ZEPHYR_SPI_FASTEST = 8000000 };

/*
 * Timed pulses: the recorder's controller needs no pad for its clock here, and its two
 * blocks reach the pads of their own port alone, P1.
 */
#define	SMLM_ZEPHYR_PULSE_CLOCK	SMLM_ZEPHYR_NO_PAD

static inline bool
smlm_zephyr_pulse_reaches(uint32_t pad)
{
	return (pad / 32 == 1);
}

/*
 * What a call gives the chip's temperature sensor.  A measurement takes 36
 * microseconds as the datasheet has it, which states no most.
 */
enum { SMLM_ZEPHYR_TEMPERATURE_WAIT_US = 45 };

/*
 * What the thread that measures takes of the memory of a program that has it, beside
 * the radio and with the kernel's names of threads, which the tests' firmwares have.
 */
enum { SMLM_ZEPHYR_TEMPERATURE_PLACE = 808 };

/* Whether a pad is a PWM channel's, and which. */
static inline bool
smlm_zephyr_has_channel(uint32_t pad)
{
	return (pad == SMLM_ZEPHYR_LED1 || pad == SMLM_ZEPHYR_LED3);
}

#define	SMLM_ZEPHYR_PWM_OUTPUT_OF(pad)	((pad) == SMLM_ZEPHYR_LED1 ? 0u : 1u)

/* Whether the pad's one use is an LED that the pad, low, lights: on no pad here. */
static inline bool
smlm_zephyr_lit_low(uint32_t pad)
{
	(void)pad;
	return (false);
}

#endif /* !SMLM_ZEPHYR_NRF54L15_BOARD_H */
