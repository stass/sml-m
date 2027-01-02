/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The places in the table of a board beside its chip's GPIOs; the unit of a PWM
 * output, which has its slice, the chip's PWM counter, as well as its pad; the unit
 * of an analog input, which has the pad that the chip gives it; the unit of a strip
 * of color LEDs, which has its generator beside its pad; that of a pair of pads
 * for the I2C bus (i2c_pads.h), which has the one bus of the firmware; that of the SPI
 * bus (spi_pads.h), which has its three pads; and that of a serial line's half
 * (serial_pads.h), which has its half of a UART; and that of the chip's temperature
 * sensor, which has no pad.  And what the port keeps in the place of a PWM output.
 *
 * A board has a generator for a strip on a pad of the user's choice, and one for its
 * own color LED if it has one.
 */

#ifndef SMLM_RP2_BOARD_H
#define	SMLM_RP2_BOARD_H

#include <stddef.h>

#include "analog.h"
#include "chip.h"
#include "generator.h"
#include "i2c_pads.h"
#include "input.h"
#include "pins.h"
#include "pwm.h"
#include "pwm_wave.h"
#include "recorder.h"
#include "serial_pads.h"
#include "spi_pads.h"
#include "temperature.h"

enum {
	SMLM_RP2_FIRST_SLICE = SMLM_CHIP_PADS,
	SMLM_RP2_FIRST_GENERATOR = SMLM_RP2_FIRST_SLICE +
	    SMLM_CHIP_PWM_COUNTERS,
	SMLM_RP2_BUS_PIN = SMLM_RP2_FIRST_GENERATOR +
	    SMLM_RP2_GENERATORS,
	SMLM_RP2_FIRST_HALF,
	SMLM_RP2_PIN_COUNT = SMLM_RP2_FIRST_HALF + SMLM_CHIP_UARTS * 2
};

#ifdef SMLM_RP2_SEED_SLICE_LEFT_OUT
#define	SMLM_RP2_PWM_PINS	1
#else
#define	SMLM_RP2_PWM_PINS	2
#endif
#define	SMLM_RP2_PWM_UNIT(id, printed, pad)				\
	[SMLM_PWM_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (pad), SMLM_RP2_FIRST_SLICE + \
		SMLM_CHIP_PWM_COUNTER_OF(pad) },				\
	    .pin_count = SMLM_RP2_PWM_PINS },

/*
 * A PWM output's place: the wave that the slice makes, or is to load, of 0 counts
 * when it has neither, and whether the load is due.
 */
typedef struct smlm_rp2_output {
	smlm_pwm_place_t	place;
	bool			due;
	smlm_rp2_wave_t	wave;
} smlm_rp2_output_t;
static_assert(offsetof(smlm_rp2_output_t, place) == 0, "what begins a place");

#define	SMLM_RP2_PWM_ENTRY(id, printed, pad)				\
	SMLM_PWM_ENTRY_WITH(sizeof(smlm_rp2_output_t), id, printed, pad)

#define	SMLM_RP2_ANALOG_UNIT(id, printed, input)			\
	[SMLM_ANALOG_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ SMLM_CHIP_FIRST_ANALOG + (input) }, \
	    .pin_count = 1 },

/*
 * What the port has of the converter beside an analog input's functions (analog.h).
 * smlm_rp2_converter_on turns it on, with the bias of the chip's temperature sensor, and
 * waits a millisecond if it was off.  smlm_rp2_converted makes one conversion of an input,
 * a pad's or the sensor's, and stores its count; false is one that failed or was not done
 * in its time, and stores nothing.  The others are the pull-up of a claimed input's pad,
 * and the converter off again.
 */
void		smlm_rp2_converter_on(void);
[[nodiscard]] bool	smlm_rp2_converted(uint32_t input, uint32_t *count);
void		smlm_rp2_analog_pull_up(uint32_t input);
void		smlm_rp2_analog_off(void);

/* The chip's temperature sensor: a unit without a pin, and an entry without a place. */
#define	SMLM_RP2_TEMPERATURE_NUMBER	SMLM_RP2_UNIT_TEMPERATURE,
#define	SMLM_RP2_TEMPERATURE_UNIT					\
	[SMLM_RP2_UNIT_TEMPERATURE] = { .pin_count = 0 },
#define	SMLM_RP2_TEMPERATURE_ENTRY					\
	SMLM_TEMPERATURE_ENTRY(SMLM_RP2_UNIT_TEMPERATURE, 0)

/*
 * What the board keeps without power: a unit without a pin, whose devices are judged
 * together, and its entries.  The firmware makes the room of the store before an engine
 * loads a program with a kept value, and carries the store's operations out (keep.h).  A
 * board's file that names one of these includes keep.h and store_check.h.
 */
#define	SMLM_RP2_STORE	smlm_store_devices_t *smlm_rp2_kept
#define	SMLM_RP2_STORE_NUMBER	SMLM_RP2_UNIT_STORE,
#define	SMLM_RP2_STORE_UNIT						\
	[SMLM_RP2_UNIT_STORE] = { .check = smlm_store_check },
#define	SMLM_RP2_STORE_ENTRY						\
	SMLM_STORE_BYTES_ENTRY(&smlm_rp2_kept, SMLM_RP2_UNIT_STORE),	\
	SMLM_STORE_NUMBER_ENTRY(&smlm_rp2_kept, SMLM_RP2_UNIT_STORE),

/* Names the chip of a board, on whose definitions alone its file compiles. */
#define	SMLM_RP2_BOARD_ON(chip)						\
	static_assert(SMLM_CHIP_IS_##chip, "the board's chip")

/* The number that a generator has among a board's pins. */
#define	SMLM_RP2_GENERATOR_PIN(number)					\
	(SMLM_RP2_FIRST_GENERATOR + (number))

/*
 * The strips of a board: the generator that they share, of which a board's file
 * has one, and what makes of a list of its pads the units' numbers, the units and
 * the entries, which admit every order of a pixel's bytes.  Two names of one pad
 * are two units.
 */
enum { SMLM_RP2_LED_MACHINE, SMLM_RP2_STRIP_MACHINE };

#define	SMLM_RP2_STRIP_PIXELS	512
#define	SMLM_RP2_STRIP_GENERATOR					\
	SMLM_RP2_GENERATOR(strip_generator, SMLM_RP2_STRIP_MACHINE, \
	    SMLM_RP2_STRIP_PIXELS)

#ifdef SMLM_RP2_SEED_GENERATOR_LEFT_OUT
/* Seeded fault: each strip has a generator to itself, as far as a load knows. */
#define	SMLM_RP2_STRIP_GENERATOR_PIN(pad)	(pad)
#else
#define	SMLM_RP2_STRIP_GENERATOR_PIN(pad)				\
	SMLM_RP2_GENERATOR_PIN(SMLM_RP2_STRIP_MACHINE)
#endif
#define	SMLM_RP2_STRIP_NUMBER(id, printed, pad)	SMLM_STRIP_UNIT_##id,
#define	SMLM_RP2_STRIP_UNIT(id, printed, pad)				\
	SMLM_COLOR_LED_UNIT(SMLM_STRIP_UNIT_##id, pad,			\
	    SMLM_RP2_STRIP_GENERATOR_PIN(pad))
#define	SMLM_RP2_STRIP_ENTRY(id, printed, pad)				\
	SMLM_COLOR_LED_ENTRY(SMLM_STRIP_UNIT_##id, printed, pad,	\
	    strip_generator, SMLM_KINDS_WORD_ColorLed_strip_order_grb,	\
	    SMLM_KINDS_WORD_ColorLed_strip_order_rbg,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_rgbw)

/*
 * A board's own color LED, a part that takes green, red, blue: its generator, of
 * which the board's file has one, its unit and its entry.
 */
#define	SMLM_RP2_OWN_LED_GENERATOR					\
	SMLM_RP2_GENERATOR(led_generator, SMLM_RP2_LED_MACHINE, 1)
#define	SMLM_RP2_OWN_LED_UNIT(id, pad)					\
	SMLM_COLOR_LED_UNIT(id, pad,					\
	    SMLM_RP2_GENERATOR_PIN(SMLM_RP2_LED_MACHINE))
#define	SMLM_RP2_OWN_LED_ENTRY(in, printed, pad)			\
	SMLM_COLOR_LED_ENTRY(in, printed, pad, led_generator,		\
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_default,		\
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb)

/*
 * The entry of a button to ground on a pin that, low, also pulls down the flash's
 * chip select: it admits the pull up alone.
 */
#define	SMLM_RP2_BUTTON_ENTRY(id, printed, pin)				\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

#endif /* !SMLM_RP2_BOARD_H */
