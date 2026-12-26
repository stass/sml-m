/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* For a test whose board has a temperature sensor that no case of it reads. */

#include <stdlib.h>

#include "temperature.h"

int32_t
smlm_temperature_measure(void)
{
	abort();
}
