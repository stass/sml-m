/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the BBC micro:bit V2 under Zephyr, of the lists of the board's contacts, its
 * LEDs and its buttons (microbit_contacts.h).  Each contact of the edge connector is an
 * output and an input, and either half of the serial line that is not the console's.  The
 * chip's temperature is no pad's, nor is the radio, which the table of a firmware with the
 * radio's driver has.
 *
 * I2C is the bus on the contacts that the pinout gives it, P20 for the data and P19 for
 * the clock.  INTERNAL is the one inside the board, on pads that no contact has, with the
 * chip that senses motion and the magnetic field.  The interface chip is on it too, where
 * it takes commands to erase its flash and to put the board to sleep.  So INTERNAL admits
 * no address but those of the sensors that the makers fit, from 0x19 to 0x1F; the
 * interface chip's begin at 0x70.  And it runs at the slow clock alone, since the
 * interface chip hears it too and nobody has read what that chip bears.
 *
 * P0, P1 and P2 make waves too, and so does the pad of the board's own speaker, which is
 * nothing else here: a level on it moves nothing.  SPEAKER is the name of two entries, a
 * wave and an output of samples, with the same pad and the same counter: a program has one
 * of them, and no wave on P2 beside it.
 *
 * Six contacts are an analog input too.  What part one is of the supply is measured against
 * the supply, and its voltage against the chip's own reference: so neither changes with
 * the batteries.
 *
 * MICROPHONE is the board's own, at a pad that no contact has.  The pad that feeds it has no
 * entry and no name, so no program lights its LED without listening, or listens without it.
 *
 * LOGO, TOUCH0, TOUCH1 and TOUCH2 feel a finger.  A ring's touch has the ring's pad alone, so
 * beside it a program has nothing else on that ring, and everything that does not need it.
 *
 * ROW1 is an output, and a row that measures light: one pad, so a program has one of the two.
 *
 * SPI is the bus on the contacts that the pinout gives it: P13 for the clock, P15 for the
 * data out and P14 for the data in.
 *
 * PULSES times pulses on any two of the contacts.  Its controller has a pad for its clock,
 * P0.27, that nothing on the board is wired to.
 *
 * Left out: P17 and P18, which are the supply; and the two lines to the interface chip,
 * which are the console.
 */

#include "analog.h"
#include "board.h"
#include "board_radio.h"
#include "i2c_buses.h"
#include "light.h"
#include "microbit_contacts.h"
#include "microphone.h"
#include "pins.h"
#include "pwm.h"
#include "recorder.h"
#include "serial_pads.h"
#include "speaker.h"
#include "spi_bus.h"
#include "temperature.h"
#include "touch.h"

#define	BUSES(ROW)	\
	ROW(INTERNAL, "INTERNAL", 0, SMLM_ZEPHYR_INTERNAL_DATA,	\
	    SMLM_ZEPHYR_INTERNAL_CLOCK, SMLM_ZEPHYR_ACCELEROMETER, 0x1F,	\
	    smlm_i2c_slow_alone)	\
	ROW(EDGE, "I2C", 1, 1 * 32 + 0, 0 * 32 + 26,	\
	    SMLM_KINDS_LEAST_I2c_device_address,	\
	    SMLM_KINDS_GREATEST_I2c_device_address, smlm_i2c_both_speeds)

#define	HAS_COUNTER(id, printed, pad)					\
	static_assert(SMLM_ZEPHYR_PWM_OUTPUT_OF(pad) < SMLM_ZEPHYR_PWM_OUTPUTS, \
	    printed " has a counter");
SMLM_MICROBIT_WAVES(HAS_COUNTER)

/* The speaker's samples have the pad and the counter of its wave. */
#define	SOUNDS(ROW)	ROW(SOUNDS, "SPEAKER", SMLM_ZEPHYR_SPEAKER_PAD)

#define	ANALOG_UNIT(id, printed, input)					\
	[SMLM_ANALOG_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ SMLM_ZEPHYR_ANALOG_PAD_OF(input),	\
		SMLM_ZEPHYR_FIRST_ANALOG + (input) },			\
	    .pin_count = 2 },

static_assert(SMLM_ZEPHYR_FIRST_ANALOG == SMLM_ZEPHYR_FIRST_HALF + SMLM_ZEPHYR_HALVES,
    "the converter's inputs are behind the halves");

enum { SMLM_MICROBIT_TOUCHES(SMLM_TOUCH_NUMBER) };
const uint8_t smlm_touch_pins[SMLM_TOUCH_TURNS] = {
	SMLM_MICROBIT_TOUCHES(SMLM_TOUCH_PIN)
};

const uint32_t smlm_analog_full_scale = SMLM_ZEPHYR_ANALOG_FULL_MV * 1000;

enum {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_NUMBER)
	SMLM_MICROBIT_WAVES(SMLM_PWM_NUMBER)
	SOUNDS(SMLM_PWM_NUMBER)
	SMLM_MICROBIT_INPUTS(SMLM_INPUT_NUMBER)
	SMLM_MICROBIT_VOLTAGES(SMLM_ANALOG_NUMBER)
	BUSES(SMLM_ZEPHYR_I2C_NUMBER)
	SMLM_MICROBIT_LINES(SMLM_ZEPHYR_SERIAL_NUMBER)
	SPI_BUS,
	PULSES,
	THERMOMETER,
	MICROPHONE,
	SMLM_MICROBIT_TOUCHES(SMLM_TOUCH_UNIT_NUMBER)
	SMLM_MICROBIT_LIGHT_ROW(SMLM_LIGHT_UNIT_NUMBER)
	RADIO,
	MESSAGES
};

static const smlm_unit_t units[] = {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_UNIT)
	SMLM_MICROBIT_WAVES(SMLM_ZEPHYR_PWM_UNIT)
	SOUNDS(SMLM_ZEPHYR_PWM_UNIT)
	SMLM_MICROBIT_INPUTS(SMLM_INPUT_UNIT)
	SMLM_MICROBIT_VOLTAGES(ANALOG_UNIT)
	BUSES(SMLM_ZEPHYR_I2C_UNIT)
	SMLM_MICROBIT_LINES(SMLM_ZEPHYR_SERIAL_UNIT)
	[SPI_BUS] = SMLM_ZEPHYR_SPI_UNIT,
	[PULSES] = SMLM_ZEPHYR_RECORDER_UNIT,
	[THERMOMETER] = { .pin_count = 0 },
	[MICROPHONE] = SMLM_ZEPHYR_MICROPHONE_UNIT,
	SMLM_MICROBIT_TOUCHES(SMLM_TOUCH_UNIT)
	SMLM_MICROBIT_LIGHT_ROW(SMLM_LIGHT_UNIT)
	[RADIO] = SMLM_ZEPHYR_RADIO_UNIT,
	[MESSAGES] = SMLM_ZEPHYR_MESSAGES_UNIT,
};

static const smlm_device_t devices[] = {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_ENTRY)
	SMLM_MICROBIT_WAVES(SMLM_ZEPHYR_PWM_ENTRY)
	SMLM_ZEPHYR_SPEAKER_ENTRY(SMLM_PWM_UNIT_SOUNDS)
	SMLM_MICROBIT_INPUT_ENTRIES
	SMLM_MICROBIT_VOLTAGES(SMLM_ANALOG_ENTRY)
	BUSES(SMLM_ZEPHYR_I2C_ENTRY)
	SMLM_MICROBIT_LINES(SMLM_ZEPHYR_SERIAL_ENTRY)
	SMLM_ZEPHYR_SPI_ENTRY(SPI_BUS)
	SMLM_ZEPHYR_RECORDER_ENTRY(PULSES)
	SMLM_TEMPERATURE_ENTRY(THERMOMETER, SMLM_ZEPHYR_TEMPERATURE_PLACE)
	SMLM_ZEPHYR_MICROPHONE_ENTRY(MICROPHONE)
	SMLM_MICROBIT_TOUCHES(SMLM_TOUCH_ENTRY)
	SMLM_MICROBIT_LIGHT_ROW(SMLM_LIGHT_ENTRY)
	SMLM_ZEPHYR_RADIO_ENTRIES(RADIO)
	SMLM_ZEPHYR_MESSAGES_ENTRIES(MESSAGES)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units),
	.pin_count = SMLM_ZEPHYR_PINS
};
