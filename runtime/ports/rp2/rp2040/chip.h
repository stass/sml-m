/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board's table and a driver ask of their chip, here the RP2040: its pads,
 * its analog inputs and its PWM counters.  Each chip that the port runs on has
 * this header under the same names, so what includes it names no chip.  It has no
 * register, so the tests on a host compile a board's table with it; the registers'
 * header (chip_registers.h) holds these numbers to pico-sdk's.
 */

#ifndef SMLM_CHIP_H
#define SMLM_CHIP_H

/* What a board's file, which names its chip, is held to. */
enum { SMLM_CHIP_IS_RP2040 = 1 };

enum {
	/* The pads that a program can reach, each the GPIO of its number. */
	SMLM_CHIP_PADS = 30,
	/* The converter's input 0; input n is n pads above it. */
	SMLM_CHIP_FIRST_ANALOG = 26,
	/* The converter's input behind the last pad's, the temperature sensor's. */
	SMLM_CHIP_SENSOR_INPUT = 4,
	/* The UARTs, each with a half that sends and one that receives. */
	SMLM_CHIP_UARTS = 2,
	/* The PWM counters, each of which serves some pairs of pads. */
	SMLM_CHIP_PWM_COUNTERS = 8,
	/* The system clock, which the PWM counters count too. */
	SMLM_CHIP_CLOCK_HZ = 125000000,
};

/* The PWM counter of a pad. */
#define SMLM_CHIP_PWM_COUNTER_OF(pad)	((pad) / 2 % SMLM_CHIP_PWM_COUNTERS)

/* Whether a pad has a half of a UART that carries bytes, and the function that gives it. */
#define SMLM_CHIP_HAS_UART(pad)	((pad) % 4 < 2)
#define SMLM_CHIP_UART_FUNCTION(pad)	2u

/*
 * The longest from one feed to the next before the chip is reset, which chip_start.h holds
 * to the counter's width.
 */
#define SMLM_CHIP_FEED_PERIOD_US	8388607u

/* A figure of the app slot of the chip, by its name in the slot's header. */
#define SMLM_CHIP_SLOT(figure)	SMLM_SLOT_RP2040_##figure

/* The console's USB product, pico-sdk's for a firmware of the chip. */
#define SMLM_CHIP_USB_PRODUCT	0x000a

#endif
