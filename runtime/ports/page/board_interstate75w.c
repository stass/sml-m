/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Pimoroni Interstate 75 W that a page draws, of the lists and the rows
 * that the board's own table is made from (ports/rp2/rp2350/board_interstate75w.c): the
 * two lines of its connector, each as an output pin and as an input pin; its three
 * buttons; the recorder of timed pulses; its color LED; and the socket with the panel.
 *
 * Seeded fault: SMLM_PAGE_SEED_NAMED_WRONG gives the socket another name.
 */

#include "board.h"
#include "clockwork.h"
#include "interstate75w_contacts.h"
#include "led_line.h"
#include "matrix.h"
#include "panel_line.h"
#include "pulses.h"

SMLM_RP2_BOARD_ON(RP2350);

/* No entry of the table reads a voltage. */
const uint32_t smlm_analog_full_scale = 0;

enum {
	SMLM_INTERSTATE75W_CONNECTOR(SMLM_PIN_NUMBER)
	SMLM_INTERSTATE75W_CONNECTOR(SMLM_INPUT_NUMBER)
	SMLM_INTERSTATE75W_BUTTONS(SMLM_INPUT_NUMBER)
	SMLM_INTERSTATE75W_BOOT(SMLM_INPUT_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	UNIT_LED,
	UNIT_PANEL
};

#define	OWN_LED_UNIT(id, printed, pad)	SMLM_RP2_OWN_LED_UNIT(UNIT_##id, pad)
#define	OWN_LED_ENTRY(id, printed, pad)	\
	SMLM_RP2_OWN_LED_ENTRY(UNIT_##id, printed, pad)
#ifdef SMLM_PAGE_SEED_NAMED_WRONG
#define	PANEL_ENTRY(id, printed, pad)	\
	SMLM_HUB75_ENTRY(UNIT_##id, "HUB57", pad, panel)
#else
#define	PANEL_ENTRY(id, printed, pad)	\
	SMLM_HUB75_ENTRY(UNIT_##id, printed, pad, panel)
#endif

SMLM_RP2_OWN_LED_GENERATOR;

SMLM_PAGE_OWN_PANEL(panel);
const smlm_page_matrix_wires_t *const smlm_page_matrix = NULL;

static const smlm_unit_t units[] = {
	SMLM_INTERSTATE75W_CONNECTOR(SMLM_PIN_UNIT)
	SMLM_INTERSTATE75W_CONNECTOR(SMLM_INPUT_UNIT)
	SMLM_INTERSTATE75W_BUTTONS(SMLM_INPUT_UNIT)
	SMLM_INTERSTATE75W_BOOT(SMLM_INPUT_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_INTERSTATE75W_LED(OWN_LED_UNIT)
	SMLM_PANEL_SOCKET_UNIT(UNIT_PANEL)
};

static const smlm_device_t devices[] = {
	SMLM_INTERSTATE75W_CONNECTOR(SMLM_PIN_ENTRY)
	SMLM_INTERSTATE75W_CONNECTOR(SMLM_INPUT_ENTRY)
	SMLM_INTERSTATE75W_BUTTONS(SMLM_INPUT_ENTRY)
	SMLM_INTERSTATE75W_BOOT(SMLM_RP2_BUTTON_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_INTERSTATE75W_LED(OWN_LED_ENTRY)
	SMLM_INTERSTATE75W_PANEL(PANEL_ENTRY)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};

const smlm_page_clockwork_t *const smlm_page_clockworks[] = {
	&(const smlm_page_clockwork_t){
	    .serve = smlm_page_led_line_serve, .due = smlm_page_led_line_due,
	    .end = smlm_page_led_line_end },
	&(const smlm_page_clockwork_t){
	    .serve = smlm_page_panel_line_serve, .due = smlm_page_panel_line_due,
	    .end = smlm_page_panel_line_end },
	&(const smlm_page_clockwork_t){
	    .serve = smlm_page_pulses_serve, .due = smlm_page_pulses_due,
	    .end = smlm_page_pulses_end },
	NULL
};
