/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* For a test whose board has a microphone, which no case of it listens to. */

#include <stdlib.h>

#include "smlm_zephyr.h"

void
smlm_zephyr_microphone_open(void)
{
}

void
smlm_zephyr_microphone_start(int16_t *first, int16_t *second, uint32_t count, uint32_t rate)
{
	(void)first;
	(void)second;
	(void)count;
	(void)rate;
	abort();
}

void
smlm_zephyr_microphone_stop(void)
{
	abort();
}

uint32_t
smlm_zephyr_microphone_lock(void)
{
	return (0);
}

void
smlm_zephyr_microphone_unlock(uint32_t before)
{
	(void)before;
}
