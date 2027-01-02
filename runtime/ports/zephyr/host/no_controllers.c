/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI controller, the recorder's, the clock and the doorbell for a program that has the
 * drivers of a board's table and runs nothing by them.
 */

#include <stdlib.h>

#include "smlm_zephyr.h"

uint32_t
smlm_zephyr_spi_divisor(uint32_t rate)
{
	(void)rate;
	abort();
}

uint32_t
smlm_zephyr_spi_half_us(uint32_t divisor)
{
	(void)divisor;
	abort();
}

void
smlm_zephyr_spi_claim(uint32_t clock, uint32_t out, uint32_t in)
{
	(void)clock;
	(void)out;
	(void)in;
	abort();
}

void
smlm_zephyr_spi_open(uint32_t divisor, uint32_t mode)
{
	(void)divisor;
	(void)mode;
	abort();
}

void
smlm_zephyr_spi_close(void)
{
	abort();
}

void
smlm_zephyr_spi_send(const uint8_t *bytes, uint32_t count)
{
	(void)bytes;
	(void)count;
	abort();
}

void
smlm_zephyr_spi_receive(uint8_t *bytes, uint32_t wanted)
{
	(void)bytes;
	(void)wanted;
	abort();
}

bool
smlm_zephyr_spi_moved(uint32_t *count)
{
	(void)count;
	abort();
}

void
smlm_zephyr_spi_pend(void)
{
	abort();
}

void
smlm_zephyr_spi_pause(uint32_t us)
{
	(void)us;
	abort();
}

uint32_t
smlm_zephyr_spi_lock(void)
{
	abort();
}

void
smlm_zephyr_spi_unlock(uint32_t before)
{
	(void)before;
	abort();
}

void
smlm_zephyr_recorder_open(uint32_t pad)
{
	(void)pad;
	abort();
}

void
smlm_zephyr_recorder_drive(uint32_t pad)
{
	(void)pad;
	abort();
}

uint32_t
smlm_zephyr_recorder_begin(const smlm_zephyr_recorder_turn_t *turn)
{
	(void)turn;
	abort();
}

bool
smlm_zephyr_recorder_ended(uint32_t *words)
{
	(void)words;
	abort();
}

void
smlm_zephyr_recorder_pend(void)
{
	abort();
}

uint32_t
smlm_zephyr_recorder_lock(void)
{
	abort();
}

void
smlm_zephyr_recorder_unlock(uint32_t before)
{
	(void)before;
	abort();
}

const uint32_t smlm_zephyr_tick_hz = 1000000;

uint64_t
smlm_zephyr_now(void)
{
	abort();
}

void
smlm_zephyr_doorbell_ring(void)
{
	abort();
}
