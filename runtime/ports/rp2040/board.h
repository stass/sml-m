/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The places in a table of an RP2040 board beside its 30 GPIOs; the unit of a PWM
 * output, which has its slice as well as its pad, GPIO n being on slice n / 2,
 * modulo 8; the unit of an analog input n, which has GPIO 26 + n; and the unit of
 * a strip of color LEDs, which has its generator beside its pad.
 *
 * A board has a generator for a strip on a pad of the user's choice, whose frame
 * is large, and one for its own color LED if it has one.
 */

#ifndef SMLM_RP2040_BOARD_H
#define	SMLM_RP2040_BOARD_H

#include "analog.h"
#include "generator.h"
#include "input.h"
#include "pins.h"
#include "pwm.h"

enum {
	SMLM_RP2040_GPIOS = 30,
	SMLM_RP2040_FIRST_ANALOG = 26,
	SMLM_RP2040_SLICES = 8,
	SMLM_RP2040_FIRST_SLICE = SMLM_RP2040_GPIOS,
	SMLM_RP2040_FIRST_GENERATOR = SMLM_RP2040_FIRST_SLICE + SMLM_RP2040_SLICES,
	SMLM_RP2040_PIN_COUNT = SMLM_RP2040_FIRST_GENERATOR +
	    SMLM_RP2040_GENERATORS
};

#define	SMLM_RP2040_SLICE_OF(pad)	((pad) / 2 % SMLM_RP2040_SLICES)

#ifdef SMLM_RP2040_SEED_SLICE_LEFT_OUT
#define	SMLM_RP2040_PWM_PINS	1
#else
#define	SMLM_RP2040_PWM_PINS	2
#endif
#define	SMLM_RP2040_PWM_UNIT(id, printed, pad)				\
	[SMLM_PWM_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (pad), SMLM_RP2040_FIRST_SLICE + \
		SMLM_RP2040_SLICE_OF(pad) },				\
	    .pin_count = SMLM_RP2040_PWM_PINS },

#define	SMLM_RP2040_ANALOG_UNIT(id, printed, input)			\
	[SMLM_ANALOG_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ SMLM_RP2040_FIRST_ANALOG + (input) }, \
	    .pin_count = 1 },

/* The number that a generator has among a board's pins. */
#define	SMLM_RP2040_GENERATOR_PIN(number)				\
	(SMLM_RP2040_FIRST_GENERATOR + (number))

/*
 * The strips of a board: the generator that they share, of which a board's file
 * has one, and what makes of a list of its pads the units' numbers, the units and
 * the entries, which admit every order of a pixel's bytes.  Two names of one pad
 * are two units.
 */
enum { SMLM_RP2040_LED_MACHINE, SMLM_RP2040_STRIP_MACHINE };

#define	SMLM_RP2040_STRIP_PIXELS	512
#define	SMLM_RP2040_STRIP_GENERATOR					\
	SMLM_RP2040_GENERATOR(strip_generator, SMLM_RP2040_STRIP_MACHINE, \
	    SMLM_RP2040_STRIP_PIXELS)

#ifdef SMLM_RP2040_SEED_GENERATOR_LEFT_OUT
/* Seeded fault: each strip has a generator to itself, as far as a load knows. */
#define	SMLM_RP2040_STRIP_GENERATOR_PIN(pad)	(pad)
#else
#define	SMLM_RP2040_STRIP_GENERATOR_PIN(pad)				\
	SMLM_RP2040_GENERATOR_PIN(SMLM_RP2040_STRIP_MACHINE)
#endif
#define	SMLM_RP2040_STRIP_NUMBER(id, printed, pad)	SMLM_STRIP_UNIT_##id,
#define	SMLM_RP2040_STRIP_UNIT(id, printed, pad)			\
	SMLM_COLOR_LED_UNIT(SMLM_STRIP_UNIT_##id, pad,			\
	    SMLM_RP2040_STRIP_GENERATOR_PIN(pad))
#define	SMLM_RP2040_STRIP_ENTRY(id, printed, pad)			\
	SMLM_COLOR_LED_ENTRY(SMLM_STRIP_UNIT_##id, printed, pad,	\
	    strip_generator, SMLM_KINDS_WORD_ColorLed_strip_order_grb,	\
	    SMLM_KINDS_WORD_ColorLed_strip_order_rbg,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_rgbw)

/*
 * A board's own color LED, a part that takes green, red, blue: its generator, of
 * which the board's file has one, its unit and its entry.
 */
#define	SMLM_RP2040_OWN_LED_GENERATOR					\
	SMLM_RP2040_GENERATOR(led_generator, SMLM_RP2040_LED_MACHINE, 1)
#define	SMLM_RP2040_OWN_LED_UNIT(id, pad)				\
	SMLM_COLOR_LED_UNIT(id, pad,					\
	    SMLM_RP2040_GENERATOR_PIN(SMLM_RP2040_LED_MACHINE))
#define	SMLM_RP2040_OWN_LED_ENTRY(in, printed, pad)			\
	SMLM_COLOR_LED_ENTRY(in, printed, pad, led_generator,		\
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_default,		\
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb)

/*
 * The entry of a button to ground on a pin that, low, also pulls down the flash's
 * chip select: it admits the pull up alone.
 */
#define	SMLM_RP2040_BUTTON_ENTRY(id, printed, pin)			\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

#endif /* !SMLM_RP2040_BOARD_H */
