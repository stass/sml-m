/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit V2's table on a host: each name reaches the pad that the board's
 * published pinout gives it, an output drives that pad to its level and an end leaves
 * it so, and an input admits the pulls that the board's own resistors leave of use.  The
 * LEDs' rows and columns are outputs alone, and each column is a contact's pad too.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "input.h"
#include "pins.h"
#include "smlm_zephyr.h"

typedef enum pad { PAD_FREE, PAD_LOW, PAD_HIGH, PAD_INPUT } pad_t;

/*
 * What holds a contact: nothing, a resistor to the supply, or that and a button; or no
 * contact but a line of the LEDs.
 */
typedef enum held { LOOSE, HIGH, BUTTON, LEDS } held_t;

static const struct {
	const char	*name;
	uint32_t	 pad;
	held_t		 held;
} contacts[] = {
	{ "P0", 2, LOOSE }, { "P1", 3, LOOSE }, { "P2", 4, LOOSE },
	{ "P3", 31, LOOSE }, { "P4", 28, LOOSE }, { "P5", 14, BUTTON },
	{ "P6", 32 + 5, LOOSE }, { "P7", 11, LOOSE }, { "P8", 10, LOOSE },
	{ "P9", 9, LOOSE }, { "P10", 30, LOOSE }, { "P11", 23, BUTTON },
	{ "P12", 12, LOOSE }, { "P13", 17, LOOSE }, { "P14", 1, LOOSE },
	{ "P15", 13, LOOSE }, { "P16", 32 + 2, LOOSE }, { "P19", 26, HIGH },
	{ "P20", 32 + 0, HIGH }, { "A", 14, BUTTON }, { "B", 23, BUTTON },
	{ "ROW1", 21, LEDS }, { "ROW2", 22, LEDS }, { "ROW3", 15, LEDS },
	{ "ROW4", 24, LEDS }, { "ROW5", 19, LEDS }, { "COL1", 28, LEDS },
	{ "COL2", 11, LEDS }, { "COL3", 31, LEDS }, { "COL4", 32 + 5, LEDS },
	{ "COL5", 30, LEDS },
};

enum { CONTACTS = sizeof(contacts) / sizeof(contacts[0]) };

static pad_t pads[SMLM_ZEPHYR_PADS];

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- the glue ---- */

void
smlm_zephyr_pin_release(uint32_t pin)
{
	pads[pin] = PAD_FREE;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	pads[pin] = high ? PAD_HIGH : PAD_LOW;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	CHECK(!(up && down));
	pads[pin] = PAD_INPUT;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	return (pads[pin] == PAD_HIGH);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_doorbell_ring(void)
{
}

/* ---- the table ---- */

static uint32_t
contact_of(const char *name)
{
	uint32_t i = 0;

	while (strcmp(name, contacts[i].name) != 0)
		CHECK(++i < CONTACTS);
	return (i);
}

static void
test_output(const smlm_device_t *entry, uint32_t pad)
{
	entry->configure(entry->state, NULL, NULL, SMLM_KINDS_END_Pin_output_low);
	CHECK(pads[pad] == PAD_FREE);
	(void)entry->calls[SMLM_KINDS_OPERATION_Pin_output_set](entry->state, 1,
	    0, 0);
	CHECK(pads[pad] == PAD_HIGH);
	entry->reset(entry->state);
	CHECK(pads[pad] == PAD_LOW);
	entry->configure(entry->state, NULL, NULL,
	    SMLM_KINDS_END_Pin_output_release);
	entry->reset(entry->state);
	CHECK(pads[pad] == PAD_FREE);
}

static void
test_input(const smlm_device_t *entry, held_t held)
{
	const smlm_range_t *pull =
	    &entry->admits[SMLM_KINDS_PARAMETER_Pin_input_pull];

	CHECK(entry->ready != NULL);
	CHECK(pull->greatest == SMLM_KINDS_WORD_Pin_input_pull_up);
	CHECK(pull->least == (held == LOOSE ?
	    SMLM_KINDS_WORD_Pin_input_pull_down : held == HIGH ?
	    SMLM_KINDS_WORD_Pin_input_pull_none :
	    SMLM_KINDS_WORD_Pin_input_pull_up));
}

int
main(void)
{
	uint32_t outputs[CONTACTS] = { 0 }, inputs[CONTACTS] = { 0 };

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *entry = &smlm_board.devices[i];
		const smlm_unit_t *unit = &smlm_board.units[entry->unit];
		uint32_t contact;

		if (unit->pin_count == 0)
			continue;
		contact = contact_of(entry->name);
		CHECK(unit->pin_count == 1 && !unit->firmware);
		CHECK(unit->pins[0] == contacts[contact].pad);
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output]) {
			test_output(entry, contacts[contact].pad);
			outputs[contact]++;
		} else {
			CHECK(entry->kind ==
			    &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input]);
			test_input(entry, contacts[contact].held);
			inputs[contact]++;
		}
	}
	/* A button would short an output that is high to ground. */
	for (uint32_t i = 0; i < CONTACTS; i++) {
		CHECK(inputs[i] == (contacts[i].held == LEDS ? 0 : 1));
		CHECK(outputs[i] == (contacts[i].held == BUTTON ? 0 : 1));
	}
	puts("the table");
	return (0);
}
