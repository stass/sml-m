/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Units of waves that stand still for good, for a test that links a board's table: its
 * programs may have an output of waves, and make none.
 */

#include <stdlib.h>

#include "smlm_zephyr.h"

void
smlm_zephyr_unit_begin(uint32_t unit, const smlm_zephyr_unit_wave_t *wave)
{
	(void)unit;
	(void)wave;
	abort();
}

void
smlm_zephyr_unit_high(uint32_t unit, uint32_t high)
{
	(void)unit;
	(void)high;
	abort();
}

void
smlm_zephyr_unit_leave(uint32_t unit)
{
	(void)unit;
	abort();
}

void
smlm_zephyr_unit_stop(uint32_t unit)
{
	(void)unit;
	abort();
}

uint32_t
smlm_zephyr_unit_lock(void)
{
	return (0);
}

void
smlm_zephyr_unit_unlock(uint32_t before)
{
	(void)before;
}
