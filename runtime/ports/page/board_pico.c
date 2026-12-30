/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Raspberry Pi Pico that a page draws: the contacts at the board's
 * edge and its LED, each an output pin, from the lists that the board's own table is
 * made from.  A program that asks for another kind of device finds none here, and its
 * load is refused.
 */

#include "pico_contacts.h"
#include "pins.h"

enum {
	SMLM_PICO_CONTACTS(SMLM_PIN_NUMBER)
	SMLM_PICO_LED(SMLM_PIN_NUMBER)
};

static const smlm_unit_t units[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_UNIT)
	SMLM_PICO_LED(SMLM_PIN_UNIT)
};

static const smlm_device_t devices[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_ENTRY)
	SMLM_PICO_LED(SMLM_PIN_ENTRY)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_PINS
};
