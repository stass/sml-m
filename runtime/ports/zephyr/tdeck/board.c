/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The T-Deck's table.  Its devices are the parts inside the board, under names of what they
 * are, since nothing is printed at their pads.
 *
 * The trackball is five inputs.  Each of its four sensors turns its pad from high to low, or
 * back, at a step of the ball its way; their entries admit the pull up, or none.  The
 * ball's button joins its pad to ground, so that pad has the pull up
 * alone.  The pad chooses the chip's loader at a reset as well, and no name of the table
 * makes it an output.
 *
 * INTERNAL is the I2C bus inside the board, which no contact has: it admits the keyboard's
 * address alone, and neither the touch panel's nor the microphones'.  The clock is the
 * slow one, at which the keyboard's own firmware sets up its side.
 *
 * One unit has the pads that are the firmware's: those that its start drives, and the USB
 * port's.  No entry can take one of them, since the parts' supply and the levels at which
 * two parts keep off the bus are no program's to change.
 *
 * SMLM_TDECK_SEED_POWER has an output POWER on the supply's pad,
 * SMLM_TDECK_SEED_PRESS_DRIVEN one on that of the ball's button, SMLM_TDECK_SEED_RANGE
 * admits every address on the bus, and SMLM_TDECK_SEED_ROOM is board.h's.
 */

#include "board.h"
#include "i2c_buses.h"
#include "input.h"
#include "pins.h"
#include "smlm_zephyr.h"

#define	SENSORS(ROW)	\
	ROW(BALL_UP, "TRACKBALL_UP", SMLM_TDECK_BALL_UP)	\
	ROW(BALL_DOWN, "TRACKBALL_DOWN", SMLM_TDECK_BALL_DOWN)	\
	ROW(BALL_LEFT, "TRACKBALL_LEFT", SMLM_TDECK_BALL_LEFT)	\
	ROW(BALL_RIGHT, "TRACKBALL_RIGHT", SMLM_TDECK_BALL_RIGHT)

#define	BUTTONS(ROW)	\
	ROW(BALL_PRESS, "TRACKBALL_PRESS", SMLM_TDECK_BALL_PRESS)

#define	INPUTS(ROW)	SENSORS(ROW)	BUTTONS(ROW)

#if defined(SMLM_TDECK_SEED_POWER)
#define	OUTPUTS(ROW)	ROW(POWER, "POWER", SMLM_TDECK_SUPPLY)
#elif defined(SMLM_TDECK_SEED_PRESS_DRIVEN)
#define	OUTPUTS(ROW)	BUTTONS(ROW)
#else
#define	OUTPUTS(ROW)
#endif

static const smlm_range_t pull_up_or_none[SMLM_KINDS_PARAMETERS_Pin_input] = {
	[SMLM_KINDS_PARAMETER_Pin_input_pull] = {
	    SMLM_KINDS_WORD_Pin_input_pull_none,
	    SMLM_KINDS_WORD_Pin_input_pull_up },
};

#define	SENSOR_ENTRY(id, printed, pin)					\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    pull_up_or_none, &smlm_input_ready[pin])
#define	BUTTON_ENTRY(id, printed, pin)					\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

static const uint16_t firmware_pads[] = {
	SMLM_TDECK_SUPPLY, SMLM_TDECK_SCREEN_SELECT, SMLM_TDECK_CARD_SELECT,
	SMLM_TDECK_BACKLIGHT, SMLM_TDECK_USB_MINUS, SMLM_TDECK_USB_PLUS,
};

/*
 * The keyboard is a processor that takes a new firmware for itself over the bus, from
 * whoever sends it.  What opens that is one write of this many bytes, so no program can
 * while an exchange has room for fewer.  A keyboard that is slow takes several writes for
 * one: what it had of a write that did not end, and all that its I2C controller's memory
 * then holds.  They are fewer together too.
 */
enum { KEYBOARD = 0x55, KEYBOARD_MEMORY = 32, KEYBOARD_UPDATE_BYTES = 41 };
static_assert(SMLM_ZEPHYR_I2C_ROOM + KEYBOARD_MEMORY < KEYBOARD_UPDATE_BYTES,
    "no exchange opens an update of the keyboard's firmware");

#ifndef SMLM_TDECK_SEED_RANGE
#define	ADMITTED	KEYBOARD, KEYBOARD
#else
#define	ADMITTED	SMLM_KINDS_LEAST_I2c_device_address,	\
	SMLM_KINDS_GREATEST_I2c_device_address
#endif

#define	INTERNAL_BUS(EXPAND, ...)	EXPAND(INTERNAL, "INTERNAL", 0,		\
	SMLM_TDECK_INTERNAL_DATA, SMLM_TDECK_INTERNAL_CLOCK, __VA_ARGS__,	\
	smlm_i2c_slow_alone)

enum {
	OUTPUTS(SMLM_PIN_NUMBER)
	INPUTS(SMLM_INPUT_NUMBER)
	INTERNAL_BUS(SMLM_ZEPHYR_I2C_NUMBER, ADMITTED)
	FIRMWARE
};

static const smlm_device_t	devices[] = {
	OUTPUTS(SMLM_PIN_ENTRY)
	SENSORS(SENSOR_ENTRY)
	BUTTONS(BUTTON_ENTRY)
	INTERNAL_BUS(SMLM_ZEPHYR_I2C_ENTRY, ADMITTED)
};

static const smlm_unit_t	units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	INPUTS(SMLM_INPUT_UNIT)
	INTERNAL_BUS(SMLM_ZEPHYR_I2C_UNIT, ADMITTED)
	[FIRMWARE] = { .pins = firmware_pads,
	    .pin_count = SMLM_PIN_COUNT(firmware_pads), .firmware = 1 },
};

const smlm_board_t	smlm_board = {
	.devices = devices,
	.device_count = SMLM_PIN_COUNT(devices),
	.units = units,
	.unit_count = SMLM_PIN_COUNT(units),
	.pin_count = SMLM_TDECK_PADS,
};
