/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* For a board none of whose pads is a PWM channel's. */

#include <stdlib.h>

#include "pwm.h"

void
smlm_pwm_release(uint32_t pad)
{
	(void)pad;
	abort();
}

void
smlm_pwm_level(uint32_t pad, bool high)
{
	(void)pad;
	(void)high;
	abort();
}
