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
 * LilyGO's picture of the T-Deck Plus gives three of the four ways other pads than its
 * examples do.  The pads here are the examples', and on a T-Deck Plus each way came under its
 * own name.
 *
 * INTERNAL is the I2C bus inside the board, which no contact has: it admits the keyboard's
 * address alone, and neither the touch panel's nor that of the microphones' converter.  The
 * clock is the slow one, at which the keyboard's own firmware sets up its side.
 *
 * SPI is the bus of the screen, the radio and the card.  SCREEN_CS is the screen's select, and
 * a part's select is all that it can be: a program that held it as an output could keep the
 * screen listening while another part is spoken to.  SCREEN_DC is the screen's data or
 * command line, which holds its level behind a program for the exchange that is still on the
 * wire, and BACKLIGHT its light, which goes dark behind one.
 *
 * SPEAKER is the loudspeaker behind its amplifier, which takes samples (speaker.h), and
 * MICROPHONE one of the microphones behind their converter (microphone.h).
 *
 * RADIO is the chip's own Bluetooth, for messages and voices between boards.  The other radio,
 * on the SPI bus, has no name.
 *
 * One unit has the pads that are the firmware's: the parts' supply, the card's select and
 * the USB port's.  No entry can take one of them.
 *
 * SMLM_TDECK_SEED_POWER has an output POWER on the supply's pad,
 * SMLM_TDECK_SEED_PRESS_DRIVEN one on that of the ball's button, SMLM_TDECK_SEED_RANGE
 * admits every address on the I2C bus, SMLM_TDECK_SEED_SELECT_DRIVEN admits the screen's
 * select as an output, and SMLM_TDECK_SEED_ROOM is board.h's.
 */

#include "board.h"
#include "board_radio.h"
#include "i2c_buses.h"
#include "input.h"
#include "microphone.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "speaker.h"
#include "spi_bus.h"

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

/* The one end that the screen's data or command line has, and its light's. */
static const uint8_t command_end[] = { SMLM_KINDS_END_Pin_output_hold };
static const uint8_t light_end[] = { SMLM_KINDS_END_Pin_output_low };

/*
 * The check of the select's unit refuses every program that asks for the pad itself, which
 * would have it as an output, whatever end its line states.  A line of a part that names the
 * pad as its select is no binding at this unit, so the check is not asked then.
 */
enum { SELECT_IS_NO_OUTPUT = 1 };
static uint32_t
refuse_output(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	(void)bindings;
	(void)index;
#ifndef SMLM_TDECK_SEED_SELECT_DRIVEN
	return (SELECT_IS_NO_OUTPUT);
#else
	return (0);
#endif
}

static const uint16_t firmware_pads[] = {
	SMLM_TDECK_SUPPLY, SMLM_TDECK_CARD_SELECT, SMLM_TDECK_USB_MINUS, SMLM_TDECK_USB_PLUS,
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
	SMLM_PIN_UNIT_SCREEN_CS,
	SMLM_PIN_UNIT_SCREEN_DC,
	SMLM_PIN_UNIT_BACKLIGHT,
	SPI_BUS,
	SPEAKER,
	MICROPHONE,
	MESSAGES,
	FIRMWARE
};

static const smlm_device_t	devices[] = {
	OUTPUTS(SMLM_PIN_ENTRY)
	SENSORS(SENSOR_ENTRY)
	BUTTONS(BUTTON_ENTRY)
	INTERNAL_BUS(SMLM_ZEPHYR_I2C_ENTRY, ADMITTED)
	SMLM_PIN_ENTRY(SCREEN_CS, "SCREEN_CS", SMLM_TDECK_SCREEN_SELECT)
	SMLM_PIN_ENTRY_ENDING(SMLM_PIN_UNIT_SCREEN_DC, "SCREEN_DC", SMLM_TDECK_SCREEN_COMMAND,
	    command_end, 1)
	SMLM_PIN_ENTRY_ENDING(SMLM_PIN_UNIT_BACKLIGHT, "BACKLIGHT", SMLM_TDECK_BACKLIGHT,
	    light_end, 1)
	SMLM_ZEPHYR_SPI_ENTRY(SPI_BUS)
	SMLM_ZEPHYR_SPEAKER_ENTRY(SPEAKER)
	SMLM_ZEPHYR_MICROPHONE_ENTRY(MICROPHONE)
	SMLM_ZEPHYR_MESSAGES_ENTRIES(MESSAGES)
};

static const smlm_unit_t	units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	INPUTS(SMLM_INPUT_UNIT)
	INTERNAL_BUS(SMLM_ZEPHYR_I2C_UNIT, ADMITTED)
	[SMLM_PIN_UNIT_SCREEN_CS] = {
	    .pins = (const uint16_t[]){ SMLM_TDECK_SCREEN_SELECT }, .pin_count = 1,
	    .check = refuse_output },
	SMLM_PIN_UNIT(SCREEN_DC, "SCREEN_DC", SMLM_TDECK_SCREEN_COMMAND)
	SMLM_PIN_UNIT(BACKLIGHT, "BACKLIGHT", SMLM_TDECK_BACKLIGHT)
	[SPI_BUS] = SMLM_ZEPHYR_SPI_UNIT,
	[SPEAKER] = { .pins = (const uint16_t[]){ SMLM_ZEPHYR_SPEAKER_CLOCK,
	    SMLM_ZEPHYR_SPEAKER_WORD, SMLM_ZEPHYR_SPEAKER_DATA }, .pin_count = 3 },
	[MICROPHONE] = { .pins = (const uint16_t[]){ SMLM_ZEPHYR_MICROPHONE_MASTER,
	    SMLM_ZEPHYR_MICROPHONE_CLOCK, SMLM_ZEPHYR_MICROPHONE_WORD,
	    SMLM_ZEPHYR_MICROPHONE_DATA }, .pin_count = 4 },
	[MESSAGES] = SMLM_ZEPHYR_MESSAGES_UNIT,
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
