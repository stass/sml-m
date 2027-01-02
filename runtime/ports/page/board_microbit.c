/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the BBC micro:bit V2 that a page draws, of the lists that the board's own
 * table is made from (ports/zephyr/microbit/board.c): the contacts of its edge connector,
 * each as an output pin and as an input pin; its two buttons; the pins of its 25 LEDs; and,
 * by the names that they have there, its microphone, its speaker for sound and its radio for
 * messages and for voices.
 * A program that asks for another kind of device finds none here, and its load is refused.
 *
 * Seeded faults: SMLM_PAGE_SEED_BUTTONS_EXCHANGED gives each button the other one's pin, and
 * SMLM_PAGE_SEED_ROWS_FOR_COLUMNS has the page take the LEDs' rows for their columns.
 */

#include "air.h"
#include "analog.h"
#include "loudspeaker.h"
#include "matrix.h"
#include "microbit_contacts.h"
#include "microphone.h"
#include "panel_line.h"

/* No entry of the table reads a voltage. */
const uint32_t smlm_analog_full_scale = 0;

enum {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_NUMBER)
	SMLM_MICROBIT_INPUTS(SMLM_INPUT_NUMBER)
	UNIT_MICROPHONE,
	UNIT_SPEAKER,
	UNIT_RADIO
};

/* The pads that the schematic has for both. */
enum { MICROPHONE_PAD = 5, SPEAKER_PAD = 0 };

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
	{ .pins = (const uint16_t[]){ MICROPHONE_PAD }, .pin_count = 1 },
	{ .pins = (const uint16_t[]){ SPEAKER_PAD }, .pin_count = 1 },
	{ .pin_count = 0 }
};

#ifdef SMLM_PAGE_SEED_BUTTONS_EXCHANGED
enum { UNIT_A = SMLM_INPUT_UNIT_A, UNIT_B = SMLM_INPUT_UNIT_B };
#define	SMLM_INPUT_UNIT_A	UNIT_B
#define	SMLM_INPUT_UNIT_B	UNIT_A
#endif
static const smlm_device_t devices[] = {
	SMLM_MICROBIT_OUTPUTS(SMLM_PIN_ENTRY)
	SMLM_MICROBIT_INPUT_ENTRIES
	SMLM_SAMPLES_INPUT_ENTRY(UNIT_MICROPHONE, "MICROPHONE", &smlm_page_microphone,
	    &smlm_page_microphone_ready),
	SMLM_SAMPLES_ENTRY(UNIT_SPEAKER, "SPEAKER", &smlm_page_loudspeaker,
	    &smlm_page_loudspeaker_ready),
	SMLM_PAGE_AIR_ENTRIES(UNIT_RADIO, "RADIO")
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_PINS
};

const smlm_page_clockwork_t *const smlm_page_clockworks[] = {
	&smlm_page_microphone_clockwork, &smlm_page_loudspeaker_clockwork,
	&smlm_page_air_clockwork,
	NULL
};
