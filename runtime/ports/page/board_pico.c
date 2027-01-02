/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Raspberry Pi Pico that a page draws, of the lists and the rows that
 * the board's own table is made from (ports/rp2/board_pico.c): the contacts at the
 * board's edge, each as an output pin, an input pin, a PWM output and a strip of color
 * LEDs, the analog inputs, the pairs for the I2C bus, the recorder of timed pulses, and
 * the LED.  A program that asks for another kind of device finds none here, and its load
 * is refused.
 */

#include "board.h"
#include "clockwork.h"
#include "led_line.h"
#include "matrix.h"
#include "panel_line.h"
#include "pico_contacts.h"
#include "pulses.h"
#include "recorder.h"
#include "smlm_page.h"

SMLM_RP2_BOARD_ON(RP2040);

const uint32_t smlm_analog_full_scale = SMLM_PICO_SUPPLY_MICROVOLTS;

enum {
	SMLM_PICO_CONTACTS(SMLM_PIN_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_INPUT_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_PWM_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_NUMBER)
	SMLM_PICO_ANALOG(SMLM_ANALOG_NUMBER)
	SMLM_PICO_I2C(SMLM_RP2_I2C_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	SMLM_PICO_LED(SMLM_PIN_NUMBER)
	SMLM_PICO_LED(SMLM_PWM_NUMBER)
};

static_assert(SMLM_RP2_STRIP_PIXELS == SMLM_PAGE_STRIP_LEDS,
    "a page tells of as many LEDs as the longest strip of a board has");
SMLM_RP2_STRIP_GENERATOR;

smlm_hub75_t *const smlm_page_panel = NULL;
const smlm_page_matrix_wires_t *const smlm_page_matrix = NULL;

static const smlm_unit_t units[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_UNIT)
	SMLM_PICO_CONTACTS(SMLM_INPUT_UNIT)
	SMLM_PICO_CONTACTS(SMLM_RP2_PWM_UNIT)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_UNIT)
	SMLM_PICO_ANALOG(SMLM_RP2_ANALOG_UNIT)
	SMLM_PICO_I2C(SMLM_RP2_I2C_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_PICO_LED(SMLM_PIN_UNIT)
	SMLM_PICO_LED(SMLM_RP2_PWM_UNIT)
};

static const smlm_device_t devices[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_ENTRY)
	SMLM_PICO_CONTACTS(SMLM_INPUT_ENTRY)
	SMLM_PICO_CONTACTS(SMLM_RP2_PWM_ENTRY)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_ENTRY)
	SMLM_PICO_ANALOG(SMLM_ANALOG_ENTRY)
	SMLM_PICO_I2C(SMLM_RP2_I2C_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_PICO_LED(SMLM_PIN_ENTRY)
	SMLM_PICO_LED(SMLM_RP2_PWM_ENTRY)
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
	    .serve = smlm_page_pulses_serve, .due = smlm_page_pulses_due,
	    .end = smlm_page_pulses_end },
	NULL
};
