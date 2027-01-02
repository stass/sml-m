/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A radio that never starts, for a program that has the drivers of a board's table and runs
 * nothing by them.
 */

#include <stdlib.h>

#include "bluetooth_port.h"
#include "smlm_zephyr.h"

void
smlm_bluetooth_lock(void)
{
}

void
smlm_bluetooth_unlock(void)
{
}

void
smlm_bluetooth_wake(void)
{
}

void
smlm_bluetooth_ring(void)
{
}

void
smlm_zephyr_bluetooth_start(void)
{
}

bool
smlm_zephyr_bluetooth_enable(uint8_t address_end[2])
{
	(void)address_end;
	abort();
}

bool
smlm_zephyr_bluetooth_disable(void)
{
	abort();
}

uint64_t
smlm_zephyr_uptime_ms(void)
{
	return (0);
}

void
smlm_zephyr_bluetooth_wait(uint64_t until_ms)
{
	(void)until_ms;
	abort();
}

bool
smlm_zephyr_bluetooth_advertise(const smlm_zephyr_advertising_t *update)
{
	(void)update;
	abort();
}

bool
smlm_zephyr_bluetooth_add(smlm_zephyr_rows_t *room,
    const smlm_zephyr_characteristic_t *characteristic)
{
	(void)room;
	(void)characteristic;
	abort();
}

bool
smlm_zephyr_bluetooth_name(const uint8_t *name, uint32_t bytes)
{
	(void)name;
	(void)bytes;
	abort();
}

smlm_zephyr_told_t
smlm_zephyr_bluetooth_tell(uint32_t link, const smlm_zephyr_rows_t *rows,
    const uint8_t *bytes, uint32_t count)
{
	(void)link;
	(void)rows;
	(void)bytes;
	(void)count;
	abort();
}

void
smlm_zephyr_bluetooth_pause(void)
{
	abort();
}
