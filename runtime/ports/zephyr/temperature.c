/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's side of the chip's temperature (temperature.h).  A thread works in the
 * sensor's place, so the port that links this file has to look after its end.
 */

#ifndef SMLM_ZEPHYR_TEMPERATURE
#error "the port's quiesce and quiet (port.c) are built without the temperature"
#endif

#include "smlm_zephyr.h"
#include "temperature.h"

void
smlm_temperature_claim(void *place)
{
	smlm_zephyr_temperature_start(place);
}

int32_t
smlm_temperature_measure(void *place)
{
	int32_t temperature;

	return (smlm_zephyr_temperature(place, &temperature) ? temperature :
	    SMLM_TEMPERATURE_NONE);
}
