/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The T-Deck's table.  It has no device, so a program that asks for one is refused by its
 * name, and one unit, which has the pads that are the firmware's: those that its start
 * drives, and the USB port's.  No entry can take one of them, since the parts' supply and
 * the levels at which two parts keep off the bus are no program's to change.
 *
 * SMLM_TDECK_SEED_POWER has an output POWER on the supply's pad.
 */

#include "board.h"
#include "pins.h"
#include "smlm_zephyr.h"

static const uint16_t firmware_pads[] = {
	SMLM_TDECK_SUPPLY, SMLM_TDECK_SCREEN_SELECT, SMLM_TDECK_CARD_SELECT,
	SMLM_TDECK_BACKLIGHT, SMLM_TDECK_USB_MINUS, SMLM_TDECK_USB_PLUS,
};

#ifdef SMLM_TDECK_SEED_POWER
#define	OUTPUTS(ROW)	ROW(POWER, "POWER", SMLM_TDECK_SUPPLY)

enum { OUTPUTS(SMLM_PIN_NUMBER) FIRMWARE };

static const smlm_device_t	devices[] = { OUTPUTS(SMLM_PIN_ENTRY) };
#else
#define	OUTPUTS(ROW)

enum { FIRMWARE };
#endif

static const smlm_unit_t	units[] = {
	OUTPUTS(SMLM_PIN_UNIT)
	[FIRMWARE] = { .pins = firmware_pads,
	    .pin_count = SMLM_PIN_COUNT(firmware_pads), .firmware = 1 },
};

const smlm_board_t	smlm_board = {
#ifdef SMLM_TDECK_SEED_POWER
	.devices = devices,
	.device_count = SMLM_PIN_COUNT(devices),
#endif
	.units = units,
	.unit_count = SMLM_PIN_COUNT(units),
	.pin_count = SMLM_TDECK_PADS,
};

/* The table has no input, so no pin is asked to tell of a change. */
void
smlm_zephyr_pin_changed(uint32_t pin)
{
	(void)pin;
}
