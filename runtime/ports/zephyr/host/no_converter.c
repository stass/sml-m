/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* For a test whose board has contacts that measure a voltage, which no case of it reads. */

#include <stdlib.h>

#include "smlm_zephyr.h"

uint32_t
smlm_zephyr_analog_count(uint32_t input, bool in_volts)
{
	(void)input;
	(void)in_volts;
	abort();
}
