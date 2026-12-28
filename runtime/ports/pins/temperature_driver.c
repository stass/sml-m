/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The driver of the chip's temperature: temperature.h. */

#include "temperature.h"

const uint8_t smlm_temperature_every_end[SMLM_KINDS_ENDS_Temperature_sensor] = {
	SMLM_KINDS_END_Temperature_sensor_release,
};

static uint64_t
temperature_read(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	(void)first;
	(void)second;
	(void)third;
#ifdef SMLM_TEMPERATURE_SEED_HUNDREDTHS
	return ((uint32_t)(smlm_temperature_measure(state) / 10));
#else
	return ((uint32_t)smlm_temperature_measure(state));
#endif
}

void
smlm_temperature_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)ready;
	(void)state;
	(void)parameters;
	(void)strings;
	(void)end;
	smlm_temperature_claim(storage);
}

/* The sensor drives nothing, and no measurement's result outlives its call. */
void
smlm_temperature_reset(void *state, uint32_t end)
{
	(void)end;
	(void)state;
}

smlm_kinds_calls_Temperature_sensor_t smlm_temperature_calls = {
	[SMLM_KINDS_OPERATION_Temperature_sensor_read] = temperature_read,
};
