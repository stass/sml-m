/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Pimoroni Interstate 75 W with an RP2350, from the maker's software
 * for it (interstate75.py): the two lines of its I2C connector, each as an output pin and
 * as an input pin; its three buttons, each of which shorts its pin to ground; and LED,
 * the board's color LED, a part that takes green, red, blue.
 *
 * BOOT also takes the chip into its loader at a reset, so its pin is held as that of
 * every such button: an input with its pull up alone.
 *
 * Left out: GPIO 0 to 13, the lines of the socket for a panel, which the start holds
 * dark; and the radio's, GPIO 23, 24, 25 and 29, at rest from the start on.
 */

#include "board.h"

SMLM_RP2040_BOARD_ON(RP2350);

#define	CONNECTOR(ROW)	\
	ROW(SDA, "SDA", 20)	\
	ROW(SCL, "SCL", 21)

#define	BUTTONS(ROW)	\
	ROW(A, "A", 14)	\
	ROW(B, "B", 15)

#define	BOOT(ROW)	\
	ROW(BOOT, "BOOT", 22)

#define	LED_GPIO	18

enum {
	CONNECTOR(SMLM_PIN_NUMBER)
	CONNECTOR(SMLM_INPUT_NUMBER)
	BUTTONS(SMLM_INPUT_NUMBER)
	BOOT(SMLM_INPUT_NUMBER)
	UNIT_LED
};

SMLM_RP2040_OWN_LED_GENERATOR;

static const smlm_unit_t units[] = {
	CONNECTOR(SMLM_PIN_UNIT)
	CONNECTOR(SMLM_INPUT_UNIT)
	BUTTONS(SMLM_INPUT_UNIT)
	BOOT(SMLM_INPUT_UNIT)
	SMLM_RP2040_OWN_LED_UNIT(UNIT_LED, LED_GPIO)
};

static const smlm_device_t devices[] = {
	CONNECTOR(SMLM_PIN_ENTRY)
	CONNECTOR(SMLM_INPUT_ENTRY)
	BUTTONS(SMLM_INPUT_ENTRY)
	BOOT(SMLM_RP2040_BUTTON_ENTRY)
	SMLM_RP2040_OWN_LED_ENTRY(UNIT_LED, "LED", LED_GPIO)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2040_PIN_COUNT
};
