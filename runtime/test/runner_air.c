/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' sensor of the air: see runner_air.h. */

#include <string.h>

#include "runner_air.h"

enum {
	AIR_TRIMMING = 0x88,
	AIR_IDENTITY = 0xd0,
	AIR_RESET = 0xe0,
	AIR_HUMIDITY_TRIMMING = 0xe1,
	AIR_HUMIDITY_CONTROL = 0xf2,
	AIR_CONTROL = 0xf4,
	AIR_FILTER = 0xf5,
	AIR_COUNTS = 0xf7
};
enum { AIR_IS = 0x60, AIR_RESET_WORD = 0xb6, SKIPPED = 0x80000,
	SKIPPED_HUMIDITY = 0x8000 };

/*
 * The trimming values, as they lie in the part.  Those of temperature and pressure are
 * 27504, 26435, -1000, and 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000;
 * those of humidity 75, 362, 3, 313, -37 and 30.
 */
static const uint8_t air_trimming[] = { 0x70, 0x6b, 0x43, 0x67, 0x18, 0xfc,
	0x7d, 0x8e, 0x43, 0xd6, 0xd0, 0x0b, 0x27, 0x0b, 0x8c, 0x00, 0xf9, 0xff,
	0x8c, 0x3c, 0xf8, 0xc6, 0x70, 0x17, 0x00, 0x4b };
static const uint8_t air_humidity_trimming[] = { 0x6a, 0x01, 0x03, 0x13, 0xb9,
	0xfd, 0x1e };

/* The counts of pressure, temperature and humidity of each air. */
static const uint32_t airs[][3] = {
	{ 415148, 519888, 30000 },	/* a room */
	{ 415148, 315000, 26000 },	/* near the least temperature */
	{ 415148, 712000, 45000 },	/* near the most of all three */
	{ 825000, 519888, 19000 },	/* near the least pressure, and dry */
	{ 340000, 423000, 31000 },	/* a winter's day */
	{ 415148, 311900, 26000 },	/* colder than it measures */
	{ 330000, 519888, 30000 } };	/* a higher pressure than it measures */

static struct {
	uint8_t		registers[256];
	uint32_t	measured;
} air;

void
runner_air_power_on(void)
{
	memset(air.registers, 0, sizeof(air.registers));
	air.registers[AIR_IDENTITY] = AIR_IS;
	memcpy(air.registers + AIR_TRIMMING, air_trimming, sizeof(air_trimming));
	memcpy(air.registers + AIR_HUMIDITY_TRIMMING, air_humidity_trimming,
	    sizeof(air_humidity_trimming));
	air.registers[AIR_COUNTS] = air.registers[AIR_COUNTS + 3] = 0x80;
	air.registers[AIR_COUNTS + 6] = 0x80;
}

/* A filter gives the middle of the count and the one before. */
static void
put_count(uint8_t *at, uint32_t count)
{
	const uint32_t before =
	    (uint32_t)at[0] << 12 | (uint32_t)at[1] << 4 | at[2] >> 4;

	if ((air.registers[AIR_FILTER] & 0x1c) != 0)
		count = (count + before) / 2;
	at[0] = (uint8_t)(count >> 12);
	at[1] = (uint8_t)(count >> 4);
	at[2] = (uint8_t)(count << 4);
}

static void
measure_air(void)
{
	const uint32_t *counts =
	    airs[air.measured++ % (sizeof(airs) / sizeof(*airs))];
	const uint8_t control = air.registers[AIR_CONTROL];
	const uint32_t humidity =
	    (air.registers[AIR_HUMIDITY_CONTROL] & 7) == 0 ? SKIPPED_HUMIDITY :
	    counts[2];
	uint8_t *at = air.registers + AIR_COUNTS;

	put_count(at, (control >> 2 & 7) == 0 ? SKIPPED : counts[0]);
	put_count(at + 3, control >> 5 == 0 ? SKIPPED : counts[1]);
	at[6] = (uint8_t)(humidity >> 8);
	at[7] = (uint8_t)humidity;
}

void
runner_air_exchange(const uint8_t *sent, uint32_t count, uint8_t *reply,
    uint32_t wanted)
{
	const uint32_t first = count == 0 ? 0 : sent[0];

	if (count == 2 && first == AIR_RESET && sent[1] == AIR_RESET_WORD) {
		runner_air_power_on();
	} else if (count == 2) {
		air.registers[first] = sent[1];
		if (first == AIR_CONTROL && (sent[1] & 3) != 0 &&
		    (sent[1] & 3) != 3) {
			measure_air();
			air.registers[AIR_CONTROL] &= (uint8_t)~3;
		}
	}
	for (uint32_t i = 0; i < wanted; i++)
		reply[i] = air.registers[(first + i) % sizeof(air.registers)];
}
