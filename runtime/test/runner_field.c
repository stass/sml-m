/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' sensor of the magnetic field: see runner_field.h. */

#include <stdbool.h>
#include <string.h>

#include "runner_field.h"
#include "runner_motion.h"

enum {
	FIELD_IDENTITY = 0x4f,
	FIELD_MODE = 0x60,
	FIELD_FORM = 0x62,
	FIELD_NUMBERS = 0x68,
	FIELD_REGISTERS = 0x80
};
enum { FIELD_GOES_ON = 0x80, FIELD_IS = 0x40 };
enum { MODE_COMPENSATES = 0x80, MODE_OF = 0x03, MODE_ON_AND_ON = 0, MODE_IDLE = 0x03 };
enum { FORM_HIGH_FIRST = 0x08 };
enum { AXES = 3, NUMBER_BYTES = 2 * AXES };

static struct {
	uint8_t	registers[FIELD_REGISTERS];
	bool	is_told;	/* by a write into the numbers */
	int16_t	told[AXES];
} part;

void
runner_field_power_on(void)
{
	memset(part.registers, 0, sizeof(part.registers));
	part.registers[FIELD_IDENTITY] = FIELD_IS;
	part.registers[FIELD_MODE] = MODE_IDLE;
}

static void
measure(void)
{
	const uint8_t mode = part.registers[FIELD_MODE];
	const int16_t *field = part.is_told ? part.told : runner_motion_field();
	const uint32_t high =
	    (part.registers[FIELD_FORM] & FORM_HIGH_FIRST) != 0 ? 0 : 1;

	if ((mode & MODE_OF) != MODE_ON_AND_ON || (mode & MODE_COMPENSATES) == 0)
		return;
	for (uint32_t axis = 0; axis < AXES; axis++) {
		uint8_t *number = &part.registers[FIELD_NUMBERS + 2 * axis];
		const uint32_t counts = (uint16_t)field[axis];

		number[high] = (uint8_t)(counts >> 8);
		number[1 - high] = (uint8_t)counts;
	}
}

void
runner_field_exchange(const uint8_t *sent, uint32_t count, uint8_t *reply,
    uint32_t wanted)
{
	const uint32_t step = count > 0 && (sent[0] & FIELD_GOES_ON) != 0;
	const uint32_t first = count == 0 ? 0 : sent[0] % FIELD_REGISTERS;

	if (first == FIELD_NUMBERS && count == 1 + NUMBER_BYTES) {
		part.is_told = true;
		for (uint32_t axis = 0; axis < AXES; axis++)
			part.told[axis] = (int16_t)(sent[1 + 2 * axis] |
			    sent[2 + 2 * axis] << 8);
		return;
	}
	for (uint32_t i = 1; i < count; i++)
		part.registers[(first + step * (i - 1)) % FIELD_REGISTERS] =
		    sent[i];
	if (wanted > 0 && first < FIELD_NUMBERS + NUMBER_BYTES &&
	    first + step * (wanted - 1) >= FIELD_NUMBERS)
		measure();
	for (uint32_t i = 0; i < wanted; i++)
		reply[i] = part.registers[(first + step * i) % FIELD_REGISTERS];
}
