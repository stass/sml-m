/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' sensor of light: see runner_light.h. */

#include <stdbool.h>
#include <string.h>

#include "runner_light.h"

enum { LIGHT_SETTINGS, LIGHT_COUNT = 4, LIGHT_IDENTITY = 7, LIGHT_REGISTERS };
enum { LIGHT_OFF = 1, LIGHT_IS = 0xc481, LIGHT_SETTING = 0x1000 };

/* The lights, in counts of an eighth of the gain and a tenth of a second. */
static const uint16_t lights[] = { 200, 2790, 0, 1, 9301, 40700, 44500, 45000,
	UINT16_MAX };

static struct {
	uint16_t	registers[LIGHT_REGISTERS];
	uint32_t	counted;
} light;

void
runner_light_power_on(void)
{
	memset(light.registers, 0, sizeof(light.registers));
	light.registers[LIGHT_SETTINGS] = LIGHT_OFF;
	light.registers[LIGHT_IDENTITY] = LIGHT_IS;
}

/* A setting other than the one that the lights are listed by has twice the count. */
static void
count_light(uint16_t settings)
{
	const uint32_t count =
	    lights[light.counted++ % (sizeof(lights) / sizeof(*lights))];
	const uint32_t counted = settings == LIGHT_SETTING ? count : 2 * count;

	light.registers[LIGHT_COUNT] =
	    counted > UINT16_MAX ? UINT16_MAX : (uint16_t)counted;
}

void
runner_light_exchange(const uint8_t *sent, uint32_t count, uint8_t *reply,
    uint32_t wanted)
{
	const uint32_t of = count == 0 ? 0 : sent[0] % LIGHT_REGISTERS;

	if (count == 3) {
		const uint16_t value = (uint16_t)(sent[1] | sent[2] << 8);
		const bool was_off =
		    (light.registers[LIGHT_SETTINGS] & LIGHT_OFF) != 0;

		light.registers[of] = value;
		if (of == LIGHT_SETTINGS && was_off && (value & LIGHT_OFF) == 0)
			count_light(value);
	}
	for (uint32_t i = 0; i < wanted; i++)
		reply[i] = (uint8_t)(light.registers[of] >> 8 * (i % 2));
}
