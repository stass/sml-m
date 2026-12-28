/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * I2C buses on which nothing is ever asked, for a test that links a board's table: a
 * bus is claimed, and no program of the test starts a transfer.
 */

#include <stdlib.h>

#include "smlm_zephyr.h"

void
smlm_zephyr_i2c_claim(uint32_t bus, uint32_t data, uint32_t clock)
{
	(void)bus;
	(void)data;
	(void)clock;
}

bool
smlm_zephyr_i2c_data_high(uint32_t bus)
{
	(void)bus;
	return (true);
}

bool
smlm_zephyr_i2c_clock_high(uint32_t bus)
{
	(void)bus;
	return (true);
}

void
smlm_zephyr_i2c_clock(uint32_t bus, bool high)
{
	(void)bus;
	(void)high;
	abort();
}

void
smlm_zephyr_i2c_begin(uint32_t bus, bool fast, uint32_t address,
    uint8_t *bytes, uint32_t count, uint32_t wanted)
{
	(void)bus;
	(void)fast;
	(void)address;
	(void)bytes;
	(void)count;
	(void)wanted;
	abort();
}

void
smlm_zephyr_i2c_stop(uint32_t bus)
{
	(void)bus;
	abort();
}

void
smlm_zephyr_i2c_end(uint32_t bus)
{
	(void)bus;
	abort();
}

void
smlm_zephyr_i2c_pend(uint32_t bus)
{
	(void)bus;
	abort();
}

/* A bus sets its alarm at a reset too, to a time that never comes. */
void
smlm_zephyr_i2c_alarm(uint32_t bus, uint64_t at)
{
	(void)bus;
	if (at != UINT64_MAX)
		abort();
}

uint32_t
smlm_zephyr_i2c_lock(void)
{
	return (0);
}

void
smlm_zephyr_i2c_unlock(uint32_t before)
{
	(void)before;
}
