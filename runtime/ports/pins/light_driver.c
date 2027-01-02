/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The driver of a row of LEDs that measures light: light.h. */

#include "light.h"

enum { BRIGHTEST = 255 };

const uint8_t smlm_light_every_end[SMLM_KINDS_ENDS_Light_row] = {
	SMLM_KINDS_END_Light_row_release,
};

static uint64_t
light_set(void *state, uint32_t high, uint32_t second, uint32_t third)
{
	(void)second;
	(void)third;
	smlm_light_forget();
	smlm_pin_drive(smlm_number_of(state), high != 0);
	return (0);
}

static uint64_t
light_measure(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	(void)first;
	(void)second;
	(void)third;
	smlm_light_forget();
	smlm_pin_drive(smlm_number_of(state), false);
	smlm_light_begin(smlm_number_of(state));
	return (0);
}

/* The sooner the row was high, the more light there is. */
static uint64_t
light_level(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	uint32_t time;

	(void)state;
	(void)first;
	(void)second;
	(void)third;
	if (!smlm_light_is_over(&time))
		return (SMLM_KINDS_ERROR_Light_row_level_Empty);
	smlm_light_forget();
	return ((uint64_t)(BRIGHTEST - BRIGHTEST * time / SMLM_LIGHT_MOST) << 32);
}

void
smlm_light_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)ready;
	(void)storage;
	(void)parameters;
	(void)strings;
	smlm_light_reset(state, end);
}

void
smlm_light_reset(void *state, uint32_t end)
{
	(void)end;
	smlm_light_forget();
	smlm_pin_release(smlm_number_of(state));
}

smlm_kinds_calls_Light_row_t smlm_light_calls = {
	[SMLM_KINDS_OPERATION_Light_row_level] = light_level,
	[SMLM_KINDS_OPERATION_Light_row_measure] = light_measure,
	[SMLM_KINDS_OPERATION_Light_row_set] = light_set,
};
