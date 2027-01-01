/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board's table and a driver ask of their chip, here the RP2350
 * (../rp2040/chip.h has the same names).  Its two packages are one chip with
 * 30 or 48 of its pads outside; a build for the larger one defines
 * SMLM_RP2350B.
 */

#ifndef SMLM_CHIP_H
#define SMLM_CHIP_H

/* What a board's file, which names its chip, is held to. */
enum { SMLM_CHIP_IS_RP2350 = 1 };

enum {
	/*
	 * The pads that a program can reach, each the GPIO of its number; the
	 * converter's input 0, where input n is n pads above it; and the input
	 * behind the last pad's, the temperature sensor's.
	 */
#ifndef SMLM_RP2350B
	SMLM_CHIP_PADS = 30,
	SMLM_CHIP_FIRST_ANALOG = 26,
	SMLM_CHIP_SENSOR_INPUT = 4,
#else
	SMLM_CHIP_PADS = 48,
	SMLM_CHIP_FIRST_ANALOG = 40,
	SMLM_CHIP_SENSOR_INPUT = 8,
#endif
	/* The UARTs, each with a half that sends and one that receives. */
	SMLM_CHIP_UARTS = 2,
	/* The PWM counters, each of which serves some pairs of pads. */
	SMLM_CHIP_PWM_COUNTERS = 12,
	/* The system clock, which the PWM counters count too. */
	SMLM_CHIP_CLOCK_HZ = 150000000,
};

/*
 * The PWM counter of a pad: the first eight serve pads 0 to 31 as the
 * RP2040's do, and the last four the pads above.
 */
#ifndef SMLM_RP2350_SEED_RP2040_COUNTERS
#define SMLM_CHIP_PWM_COUNTER_OF(pad)					\
	((pad) < 32 ? (pad) / 2 % 8 : 8 + (pad) / 2 % 4)
#else
/* The seed: the RP2040's map. */
#define SMLM_CHIP_PWM_COUNTER_OF(pad)	((pad) / 2 % 8)
#endif

/* Every pad has a half of a UART that carries bytes, by one of two functions. */
#define SMLM_CHIP_HAS_UART(pad)	((pad) < SMLM_CHIP_PADS)
#define SMLM_CHIP_UART_FUNCTION(pad)	((pad) % 4 < 2 ? 2u : 11u)

/* A figure of the app slot of the chip, by its name in the slot's header. */
#define SMLM_CHIP_SLOT(figure)	SMLM_SLOT_RP2350_##figure

/* The console's USB product, pico-sdk's for a firmware of the chip. */
#define SMLM_CHIP_USB_PRODUCT	0x0009

#endif
