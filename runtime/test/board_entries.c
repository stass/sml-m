/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * board_entries_BOARD
 *
 * Prints the table of the board that this is built with, a line for each entry: its
 * kind, as a program names its type, the name that a project file has for it, the pins
 * that it occupies, in the order of its unit, and the number of the whole that its unit
 * is a part of, as a serial line of its two directions, or 0.  A tab is between the
 * four, and a space between two pins.  A pin above the chip's pads stands for what the
 * chip has behind them, as the counter of a wave: of two entries with one pin in common
 * a program has one at a time, unless they are entries of one unit.
 *
 * The website's page of the board is made from this.
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "smlm_kinds.h"
#include "smlmicro.h"

extern const smlm_board_t BOARD;

static const char *const kind_names[] = {
	[SMLM_KINDS_KIND_Analog_input] = "Analog.input",
	[SMLM_KINDS_KIND_Bluetooth_advertisement] = "Bluetooth.advertisement",
	[SMLM_KINDS_KIND_Bluetooth_characteristic] =
	    "Bluetooth.characteristic",
	[SMLM_KINDS_KIND_ColorLed_strip] = "ColorLed.strip",
	[SMLM_KINDS_KIND_I2c_device] = "I2c.device",
	[SMLM_KINDS_KIND_Pin_input] = "Pin.input",
	[SMLM_KINDS_KIND_Pin_output] = "Pin.output",
	[SMLM_KINDS_KIND_Pulse_line] = "Pulse.line",
	[SMLM_KINDS_KIND_Pwm_output] = "Pwm.output",
	[SMLM_KINDS_KIND_Samples_output] = "Samples.output",
	[SMLM_KINDS_KIND_Spi_device] = "Spi.device",
	[SMLM_KINDS_KIND_Stream_reader] = "Stream.reader",
	[SMLM_KINDS_KIND_Stream_writer] = "Stream.writer",
	[SMLM_KINDS_KIND_Temperature_sensor] = "Temperature.sensor",
};
static_assert(sizeof(kind_names) / sizeof(kind_names[0]) == SMLM_KINDS_COUNT,
    "each kind has its name here");

int
main(void)
{
	for (uint32_t i = 0; i < BOARD.device_count; i++) {
		const smlm_device_t *entry = &BOARD.devices[i];
		const smlm_unit_t *unit = &BOARD.units[entry->unit];

		printf("%s\t%s\t", kind_names[entry->kind - smlm_kinds_table],
		    entry->name);
		for (uint32_t pin = 0; pin < unit->pin_count; pin++)
			printf("%s%u", pin == 0 ? "" : " ",
			    (unsigned)unit->pins[pin]);
		printf("\t%u\n", (unsigned)unit->whole);
	}
	return (fflush(stdout) == 0 && !ferror(stdout) ? EXIT_SUCCESS :
	    EXIT_FAILURE);
}
