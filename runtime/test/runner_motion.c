/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' sensor of motion: see runner_motion.h. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runner_motion.h"

enum {
	MOTION_IDENTITY = 0x0f,
	MOTION_RATE = 0x20,
	MOTION_FILTER = 0x21,
	MOTION_FORM = 0x23,
	MOTION_PULLS = 0x28,
	MOTION_REGISTERS = 0x80
};
enum { MOTION_GOES_ON = 0x80, MOTION_IS = 0x33 };
enum { RATE_ASLEEP = 0, RATE_SHIFT = 4, RATE_COARSE = 0x08, RATE_AXES = 0x07 };
enum { FILTER_TO_NUMBERS = 0x08 };
enum { FORM_WHOLE_NUMBERS = 0x80, FORM_HIGH_FIRST = 0x40, FORM_FINE = 0x08 };

/*
 * What pulls at the three axes, in the counts of the range of 2 g by twelve bits at the top
 * of sixteen: flat, on its sides, at a half of a thousandth either way, and at both ends.
 */
enum { AXES = 3, PULL_BYTES = 2 * AXES, COUNTS_IN_ONE_G = 16384 };
static const int16_t pulls[][AXES] = { { 0, 0, 16384 }, { 8192, 0, 14192 },
	{ -16384, 0, 0 }, { 0, -4096, 15856 }, { 1024, -1024, 1008 },
	{ 32752, INT16_MIN, -1008 } };

/* How much more one count is in each range than in that of 2 g, to a whole number. */
static const int32_t coarser[] = { 1, 2, 4, 12 };

/* The pulls that a test states in their place, each until so many measurements are over. */
enum { MOST_TILTS = 64, MOST_PULL = 1999, ONE_G = 1000 };
static struct {
	uint32_t	until;
	int16_t		pull[AXES];
} tilts[MOST_TILTS];
static uint32_t	tilts_stated;

static struct {
	uint8_t		registers[MOTION_REGISTERS];
	bool		half_read[AXES];
	uint32_t	measured;
} motion;

/* Whether a number begins here, where a scan would also take spaces and other signs. */
static bool
is_number(const char *text, bool may_be_below_0)
{
	text += may_be_below_0 && *text == '-';
	return (*text >= '0' && *text <= '9');
}

bool
runner_motion_tilts(const char *text)
{
	uint32_t until = 0;

	for (uint32_t i = 0; i < MOST_TILTS; i++) {
		unsigned int count;
		int x, y, x_at, y_at, used;

		if (sscanf(text, "%5u:%n%5d,%n%5d%n", &count, &x_at, &x, &y_at,
		    &y, &used) != 3 || !is_number(text, false) ||
		    !is_number(text + x_at, true) ||
		    !is_number(text + y_at, true) ||
		    abs(x) > MOST_PULL || abs(y) > MOST_PULL)
			return (false);
		until += count;
		tilts[i].until = until;
		tilts[i].pull[0] = (int16_t)(x * COUNTS_IN_ONE_G / ONE_G);
		tilts[i].pull[1] = (int16_t)(y * COUNTS_IN_ONE_G / ONE_G);
		tilts[i].pull[2] = COUNTS_IN_ONE_G;
		tilts_stated = i + 1;
		text += used;
		if (*text == '\0')
			return (true);
		if (*text++ != '/')
			return (false);
	}
	return (false);
}

void
runner_motion_power_on(void)
{
	memset(motion.registers, 0, sizeof(motion.registers));
	memset(motion.half_read, 0, sizeof(motion.half_read));
	motion.registers[MOTION_IDENTITY] = MOTION_IS;
	motion.registers[MOTION_RATE] = RATE_AXES;
}

/* The number of an axis that is pulled so, by the settings. */
static uint32_t
number_of(uint32_t axis, int32_t pull)
{
	const uint8_t rate = motion.registers[MOTION_RATE];
	const uint8_t form = motion.registers[MOTION_FORM];
	const uint32_t kept = (rate & RATE_COARSE) != 0 ? 0xff00 :
	    (form & FORM_FINE) != 0 ? 0xfff0 : 0xffc0;
	const uint32_t number =
	    (uint32_t)(pull / coarser[form >> 4 & 3]) & kept;

	if ((rate & 1U << axis) == 0 ||
	    (motion.registers[MOTION_FILTER] & FILTER_TO_NUMBERS) != 0)
		return (0);
	if ((form & FORM_HIGH_FIRST) != 0 && (form & FORM_FINE) != 0)
		return (number >> 8 | (number & 0xff) << 8);
	return (number);
}

/* What pulls at the axes in the measurement of this number, the first being 0. */
static const int16_t *
pull_of(uint32_t measurement)
{
	uint32_t i = 0;

	if (tilts_stated == 0)
		return (pulls[measurement % (sizeof(pulls) / sizeof(*pulls))]);
	while (i + 1 < tilts_stated && measurement >= tilts[i].until)
		i++;
	return (tilts[i].pull);
}

static void
measure(void)
{
	const bool whole =
	    (motion.registers[MOTION_FORM] & FORM_WHOLE_NUMBERS) != 0;
	const int16_t *pull;

	if (motion.registers[MOTION_RATE] >> RATE_SHIFT == RATE_ASLEEP)
		return;
	pull = pull_of(motion.measured++);
	for (uint32_t axis = 0; axis < AXES; axis++) {
		uint8_t *number = &motion.registers[MOTION_PULLS + 2 * axis];
		const uint32_t counts = number_of(axis, pull[axis]);

		if (whole && motion.half_read[axis])
			continue;
		number[0] = (uint8_t)counts;
		number[1] = (uint8_t)(counts >> 8);
	}
}

static uint8_t
read_register(uint32_t of)
{
	if (of >= MOTION_PULLS && of < MOTION_PULLS + PULL_BYTES)
		motion.half_read[(of - MOTION_PULLS) / 2] = of % 2 == 0;
	return (motion.registers[of]);
}

void
runner_motion_exchange(const uint8_t *sent, uint32_t count, uint8_t *reply,
    uint32_t wanted)
{
	const uint32_t step = count > 0 && (sent[0] & MOTION_GOES_ON) != 0;
	const uint32_t first = count == 0 ? 0 : sent[0] % MOTION_REGISTERS;

	for (uint32_t i = 1; i < count; i++)
		motion.registers[(first + step * (i - 1)) % MOTION_REGISTERS] =
		    sent[i];
	if (wanted > 0 && first < MOTION_PULLS + PULL_BYTES &&
	    first + step * (wanted - 1) >= MOTION_PULLS)
		measure();
	for (uint32_t i = 0; i < wanted; i++)
		reply[i] = read_register((first + step * i) % MOTION_REGISTERS);
}
