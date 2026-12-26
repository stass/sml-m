/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The port's side of the chip's temperature (temperature.h). */

#include "smlm_zephyr.h"
#include "temperature.h"

int32_t
smlm_temperature_measure(void)
{
	int32_t temperature;

	return (smlm_zephyr_temperature(&temperature) ? temperature :
	    SMLM_TEMPERATURE_NONE);
}
