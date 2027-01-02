/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The port's side of what a board's table has beside plain pins, for tests that use none. */

#include <stdlib.h>

#include "analog.h"
#include "pwm.h"
#include "temperature.h"

void
smlm_pwm_release(void *output)
{
	(void)output;
	abort();
}

void
smlm_pwm_level(void *output, bool high)
{
	(void)output;
	(void)high;
	abort();
}

bool
smlm_pwm_wave(void *output, uint32_t period, uint32_t high)
{
	(void)output;
	(void)period;
	(void)high;
	abort();
}

const uint32_t smlm_analog_greatest = 1;

/* Of a board that lists no input. */
[[gnu::weak]] const uint32_t smlm_analog_full_scale = 1;

void
smlm_analog_claim(uint32_t input)
{
	(void)input;
	abort();
}

uint32_t
smlm_analog_count(uint32_t input, smlm_analog_scale_t scale)
{
	(void)scale;
	(void)input;
	abort();
}

void
smlm_temperature_claim(void *place)
{
	(void)place;
	abort();
}

int32_t
smlm_temperature_measure(void *place)
{
	(void)place;
	abort();
}
