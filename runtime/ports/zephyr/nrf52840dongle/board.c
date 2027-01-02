/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the nRF52840 Dongle (PCA10059) under Zephyr.  A contact has the
 * name printed beside it, its port and its number: those of the edge, and the
 * test points of the back.  Each is an output and an input, and either half of the
 * serial line.
 *
 * An LED has the letters printed at it, and each color of LD2 the color's letter
 * behind them.  A low pad lights them, and their entries stand for the light: true
 * lights it.  No contact reaches these pads.  The button joins its pad to ground
 * and has no resistor, so it has the pull up alone.
 *
 * Each color of LD2 is a level or a wave, whose high time is the time that it is
 * lit.  Both kinds go through the PWM channel that the devicetree gives the pad,
 * which holds it dark while it makes no wave: before the first set, and after an
 * end of release.  LD1 is a plain pin.  The chip's temperature is no pad's, nor is
 * the radio, which the table of a firmware with the radio's driver has.
 *
 * SPI is a bus on three contacts of one edge, for which the board prints no names: 0.13
 * for the clock, 0.15 for the data out and 0.17 for the data in.
 *
 * PULSES times pulses on any two of the contacts.  Its controller has a pad for its clock,
 * 0.27, that nothing on the board is wired to.
 *
 * Left out: 0.09 and 0.10, the NFC antenna's until the chip's configuration says
 * otherwise; the reset button's and the four that the board joins to it, which
 * IS_RESET names; and 0.00 and 0.01, the 32 kHz crystal.
 *
 * A seed, SMLM_ZEPHYR_SEED_RESET_CONTACT, has one of those four as a contact, and
 * must not compile.
 */

#include "board.h"
#include "board_radio.h"
#include "input.h"
#include "pins.h"
#include "pwm.h"
#include "recorder.h"
#include "serial_pads.h"
#include "spi_bus.h"
#include "temperature.h"

/* The pads of PWM channels. */
#define	COLORS(ROW)	\
	ROW(LD2R, "LD2R", SMLM_ZEPHYR_LD2_RED)	\
	ROW(LD2G, "LD2G", SMLM_ZEPHYR_LD2_GREEN)	\
	ROW(LD2B, "LD2B", SMLM_ZEPHYR_LD2_BLUE)

#ifdef SMLM_ZEPHYR_SEED_RESET_CONTACT
#define	SEEDED_CONTACT(ROW)	ROW(P0_21, "0.21", 0 * 32 + 21)
#else
#define	SEEDED_CONTACT(ROW)
#endif

#define	CONTACTS(ROW)	\
	SEEDED_CONTACT(ROW)	\
	ROW(P0_2, "0.02", 0 * 32 + 2)	\
	ROW(P0_13, "0.13", 0 * 32 + 13)	\
	ROW(P0_15, "0.15", 0 * 32 + 15)	\
	ROW(P0_17, "0.17", 0 * 32 + 17)	\
	ROW(P0_20, "0.20", 0 * 32 + 20)	\
	ROW(P0_22, "0.22", 0 * 32 + 22)	\
	ROW(P0_24, "0.24", 0 * 32 + 24)	\
	ROW(P0_29, "0.29", 0 * 32 + 29)	\
	ROW(P0_31, "0.31", 0 * 32 + 31)	\
	ROW(P1_0, "1.00", 1 * 32 + 0)	\
	ROW(P1_10, "1.10", 1 * 32 + 10)	\
	ROW(P1_13, "1.13", 1 * 32 + 13)	\
	ROW(P1_15, "1.15", 1 * 32 + 15)	\
	ROW(P0_4, "0.04", 0 * 32 + 4)	\
	ROW(P0_11, "0.11", 0 * 32 + 11)	\
	ROW(P0_14, "0.14", 0 * 32 + 14)	\
	ROW(P0_26, "0.26", 0 * 32 + 26)	\
	ROW(P1_1, "1.01", 1 * 32 + 1)	\
	ROW(P1_2, "1.02", 1 * 32 + 2)	\
	ROW(P1_4, "1.04", 1 * 32 + 4)	\
	ROW(P1_7, "1.07", 1 * 32 + 7)	\
	ROW(P1_11, "1.11", 1 * 32 + 11)

#define	BUTTONS(ROW)	\
	ROW(SW1, "SW1", 1 * 32 + 6)

#define	PLAIN(ROW)	\
	ROW(LD1, "LD1", SMLM_ZEPHYR_LD1)

#define	OUTPUTS(ROW)	PLAIN(ROW)	COLORS(ROW)	CONTACTS(ROW)
#define	INPUTS(ROW)	CONTACTS(ROW)	BUTTONS(ROW)

/* A program that drives one of these pads would open the board's loader. */
#define	IS_RESET(pin)							\
	((pin) == 0 * 32 + 18 || (pin) == SMLM_ZEPHYR_RESET_PAD ||	\
	    (pin) == 0 * 32 + 21 || (pin) == 0 * 32 + 23 ||		\
	    (pin) == 0 * 32 + 25)
#define	KEEPS_OFF_RESET(id, printed, pin)				\
	static_assert(!IS_RESET(pin), "a pad of the reset's");
OUTPUTS(KEEPS_OFF_RESET)
INPUTS(KEEPS_OFF_RESET)

#define	BUTTON_ENTRY(id, printed, pin)					\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

enum {
	OUTPUTS(SMLM_PIN_NUMBER)
	COLORS(SMLM_PWM_NUMBER)
	INPUTS(SMLM_INPUT_NUMBER)
	CONTACTS(SMLM_ZEPHYR_SERIAL_NUMBER)
	SPI_BUS,
	PULSES,
	THERMOMETER,
	RADIO,
	MESSAGES
};

static const smlm_unit_t units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	COLORS(SMLM_ZEPHYR_PWM_UNIT)
	INPUTS(SMLM_INPUT_UNIT)
	CONTACTS(SMLM_ZEPHYR_SERIAL_UNIT)
	[SPI_BUS] = SMLM_ZEPHYR_SPI_UNIT,
	[PULSES] = SMLM_ZEPHYR_RECORDER_UNIT,
	[THERMOMETER] = { .pin_count = 0 },
	[RADIO] = SMLM_ZEPHYR_RADIO_UNIT,
	[MESSAGES] = SMLM_ZEPHYR_MESSAGES_UNIT,
};

static const smlm_device_t devices[] = {
	OUTPUTS(SMLM_PIN_ENTRY)
	COLORS(SMLM_ZEPHYR_PWM_ENTRY)
	CONTACTS(SMLM_INPUT_ENTRY)
	BUTTONS(BUTTON_ENTRY)
	CONTACTS(SMLM_ZEPHYR_SERIAL_ENTRY)
	SMLM_ZEPHYR_SPI_ENTRY(SPI_BUS)
	SMLM_ZEPHYR_RECORDER_ENTRY(PULSES)
	SMLM_TEMPERATURE_ENTRY(THERMOMETER, SMLM_ZEPHYR_TEMPERATURE_PLACE)
	SMLM_ZEPHYR_RADIO_ENTRIES(RADIO)
	SMLM_ZEPHYR_MESSAGES_ENTRIES(MESSAGES)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units),
	.pin_count = SMLM_ZEPHYR_FIRST_HALF + SMLM_ZEPHYR_HALVES
};
