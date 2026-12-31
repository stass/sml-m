/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the BBC micro:bit V2 under Zephyr.  A contact of the edge connector
 * has the name of the board's published pinout, P0 to P20: the rings 0, 1 and 2 are
 * P0, P1 and P2.  Each is an output and an input, and either half of the serial line that
 * is not the console's.  The buttons have the letters printed beside them.
 *
 * A button joins its pad to ground against a resistor of the board's, and its pad is
 * a contact too, P5 or P11.  Both names are an input with the pull up alone, and no
 * output.  P19 and P20 have resistors of the board's that hold them high, against
 * which the pad's pull down reads nothing, so theirs leaves it out.
 *
 * The LEDs have no pad each: the one in row y and column x is lit while ROWy is high and
 * COLx is low, counted from 1 at the top left.  With no row driven none is lit, whatever
 * the columns are.  Each column is a contact too, P3, P4, P6, P7 or P10, under two names
 * as a button is.  The chip's temperature is no pad's, nor is the radio, which the table
 * of a firmware with the radio's driver has.
 *
 * I2C is the bus on the contacts that the pinout gives it, P20 for the data and P19 for
 * the clock.  INTERNAL is the one inside the board, on pads that no contact has, with the
 * chip that senses motion and the magnetic field.  The interface chip is on it too, where
 * it takes commands to erase its flash and to put the board to sleep.  So INTERNAL admits
 * no address but those of the sensors that the makers fit, from 0x19 to 0x1F; the
 * interface chip's begin at 0x70.  And it runs at the slow clock alone, since the
 * interface chip hears it too and nobody has read what that chip bears.
 *
 * SPI is the bus on the contacts that the pinout gives it: P13 for the clock, P15 for the
 * data out and P14 for the data in.
 *
 * PULSES times pulses on any two of the contacts.  Its controller has a pad for its clock,
 * P0.27, that nothing on the board is wired to.
 *
 * Left out: P17 and P18, which are the supply; the logo, the speaker and the microphone;
 * and the two lines to the interface chip, which are the console.
 */

#include "board.h"
#include "board_radio.h"
#include "i2c_buses.h"
#include "input.h"
#include "pins.h"
#include "recorder.h"
#include "serial_pads.h"
#include "spi_bus.h"
#include "temperature.h"

#define	CONTACTS(ROW)	\
	ROW(P0, "P0", 0 * 32 + 2)	\
	ROW(P1, "P1", 0 * 32 + 3)	\
	ROW(P2, "P2", 0 * 32 + 4)	\
	ROW(P3, "P3", 0 * 32 + 31)	\
	ROW(P4, "P4", 0 * 32 + 28)	\
	ROW(P6, "P6", 1 * 32 + 5)	\
	ROW(P7, "P7", 0 * 32 + 11)	\
	ROW(P8, "P8", 0 * 32 + 10)	\
	ROW(P9, "P9", 0 * 32 + 9)	\
	ROW(P10, "P10", 0 * 32 + 30)	\
	ROW(P12, "P12", 0 * 32 + 12)	\
	ROW(P13, "P13", 0 * 32 + 17)	\
	ROW(P14, "P14", 0 * 32 + 1)	\
	ROW(P15, "P15", 0 * 32 + 13)	\
	ROW(P16, "P16", 1 * 32 + 2)

/* The contacts that the board holds high. */
#define	HELD_HIGH(ROW)	\
	ROW(P19, "P19", 0 * 32 + 26)	\
	ROW(P20, "P20", 1 * 32 + 0)

#define	LEDS(ROW)	\
	ROW(ROW1, "ROW1", 0 * 32 + 21)	\
	ROW(ROW2, "ROW2", 0 * 32 + 22)	\
	ROW(ROW3, "ROW3", 0 * 32 + 15)	\
	ROW(ROW4, "ROW4", 0 * 32 + 24)	\
	ROW(ROW5, "ROW5", 0 * 32 + 19)	\
	ROW(COL1, "COL1", 0 * 32 + 28)	\
	ROW(COL2, "COL2", 0 * 32 + 11)	\
	ROW(COL3, "COL3", 0 * 32 + 31)	\
	ROW(COL4, "COL4", 1 * 32 + 5)	\
	ROW(COL5, "COL5", 0 * 32 + 30)

#define	BUTTONS(ROW)	\
	ROW(A, "A", 0 * 32 + 14)	\
	ROW(P5, "P5", 0 * 32 + 14)	\
	ROW(B, "B", 0 * 32 + 23)	\
	ROW(P11, "P11", 0 * 32 + 23)

#define	BUSES(ROW)	\
	ROW(INTERNAL, "INTERNAL", 0, SMLM_ZEPHYR_INTERNAL_DATA,	\
	    SMLM_ZEPHYR_INTERNAL_CLOCK, SMLM_ZEPHYR_ACCELEROMETER, 0x1F,	\
	    smlm_i2c_slow_alone)	\
	ROW(EDGE, "I2C", 1, 1 * 32 + 0, 0 * 32 + 26,	\
	    SMLM_KINDS_LEAST_I2c_device_address,	\
	    SMLM_KINDS_GREATEST_I2c_device_address, smlm_i2c_both_speeds)

#define	LINES(ROW)	CONTACTS(ROW)	HELD_HIGH(ROW)
#define	OUTPUTS(ROW)	CONTACTS(ROW)	HELD_HIGH(ROW)	LEDS(ROW)
#define	INPUTS(ROW)	CONTACTS(ROW)	HELD_HIGH(ROW)	BUTTONS(ROW)

static const smlm_range_t pull_up_or_none[SMLM_KINDS_PARAMETERS_Pin_input] = {
	[SMLM_KINDS_PARAMETER_Pin_input_pull] = {
	    SMLM_KINDS_WORD_Pin_input_pull_none,
	    SMLM_KINDS_WORD_Pin_input_pull_up },
};

#define	HELD_HIGH_ENTRY(id, printed, pin)				\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    pull_up_or_none, &smlm_input_ready[pin])
#define	BUTTON_ENTRY(id, printed, pin)					\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

enum {
	OUTPUTS(SMLM_PIN_NUMBER)
	INPUTS(SMLM_INPUT_NUMBER)
	BUSES(SMLM_ZEPHYR_I2C_NUMBER)
	LINES(SMLM_ZEPHYR_SERIAL_NUMBER)
	SPI_BUS,
	PULSES,
	THERMOMETER,
	RADIO
};

static const smlm_unit_t units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	INPUTS(SMLM_INPUT_UNIT)
	BUSES(SMLM_ZEPHYR_I2C_UNIT)
	LINES(SMLM_ZEPHYR_SERIAL_UNIT)
	[SPI_BUS] = SMLM_ZEPHYR_SPI_UNIT,
	[PULSES] = SMLM_ZEPHYR_RECORDER_UNIT,
	[THERMOMETER] = { .pin_count = 0 },
	[RADIO] = SMLM_ZEPHYR_RADIO_UNIT,
};

static const smlm_device_t devices[] = {
	OUTPUTS(SMLM_PIN_ENTRY)
	CONTACTS(SMLM_INPUT_ENTRY)
	HELD_HIGH(HELD_HIGH_ENTRY)
	BUTTONS(BUTTON_ENTRY)
	BUSES(SMLM_ZEPHYR_I2C_ENTRY)
	LINES(SMLM_ZEPHYR_SERIAL_ENTRY)
	SMLM_ZEPHYR_SPI_ENTRY(SPI_BUS)
	SMLM_ZEPHYR_RECORDER_ENTRY(PULSES)
	SMLM_TEMPERATURE_ENTRY(THERMOMETER, SMLM_ZEPHYR_TEMPERATURE_PLACE)
	SMLM_ZEPHYR_RADIO_ENTRIES(RADIO)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units),
	.pin_count = SMLM_ZEPHYR_FIRST_HALF + SMLM_ZEPHYR_HALVES
};
