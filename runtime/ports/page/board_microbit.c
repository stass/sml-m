/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the BBC micro:bit V2 that a page draws, of the lists that the board's own
 * table is made from (ports/zephyr/microbit/board.c): the contacts of its edge connector,
 * each as an output pin and as an input pin; its two buttons; and the pins of its 25 LEDs.
 * A program that asks for another kind of device finds none here, and its load is refused.
 *
 * Seeded faults: SMLM_PAGE_SEED_BUTTONS_EXCHANGED gives each button the other one's pin, and
 * SMLM_PAGE_SEED_ROWS_FOR_COLUMNS has the page take the LEDs' rows for their columns.
 */

#include "analog.h"
#include "matrix.h"
#include "microbit_contacts.h"
#include "panel_line.h"

/* No entry of the table reads a voltage. */
const uint32_t smlm_analog_full_scale = 0;

enum {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_NUMBER)
	SMLM_MICROBIT_INPUTS(SMLM_INPUT_NUMBER)
};

#define	PIN_OF(id, printed, pin)	(pin),
#ifdef SMLM_PAGE_SEED_ROWS_FOR_COLUMNS
#define	ROWS	SMLM_MICROBIT_LED_COLUMNS
#define	COLUMNS	SMLM_MICROBIT_LED_ROWS
#else
#define	ROWS	SMLM_MICROBIT_LED_ROWS
#define	COLUMNS	SMLM_MICROBIT_LED_COLUMNS
#endif
static const smlm_page_matrix_wires_t wires = {
	.rows = { ROWS(PIN_OF) }, .columns = { COLUMNS(PIN_OF) }
};
const smlm_page_matrix_wires_t *const smlm_page_matrix = &wires;
smlm_hub75_t *const smlm_page_panel = NULL;

static const smlm_unit_t units[] = {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_UNIT)
	SMLM_MICROBIT_INPUTS(SMLM_INPUT_UNIT)
};

#ifdef SMLM_PAGE_SEED_BUTTONS_EXCHANGED
enum { UNIT_A = SMLM_INPUT_UNIT_A, UNIT_B = SMLM_INPUT_UNIT_B };
#define	SMLM_INPUT_UNIT_A	UNIT_B
#define	SMLM_INPUT_UNIT_B	UNIT_A
#endif
static const smlm_device_t devices[] = {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_ENTRY)
	SMLM_MICROBIT_INPUT_ENTRIES
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_PINS
};
