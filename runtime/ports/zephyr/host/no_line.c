/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A serial line on which nothing comes, for a test that links a board's table. */

#include <stdlib.h>

#include "smlm_zephyr.h"

void
smlm_zephyr_line_claim(uint32_t pad, bool receives)
{
	(void)pad;
	(void)receives;
}

void
smlm_zephyr_line_receive(uint8_t *ring, uint32_t baud)
{
	(void)ring;
	(void)baud;
}

void
smlm_zephyr_line_transmit(uint32_t baud)
{
	(void)baud;
}

void
smlm_zephyr_line_drop(void)
{
}

void
smlm_zephyr_line_send(const uint8_t *bytes, uint32_t count)
{
	(void)bytes;
	(void)count;
	abort();
}

void
smlm_zephyr_line_stop(void)
{
}

void
smlm_zephyr_line_end(void)
{
}

bool
smlm_zephyr_line_quiet(void)
{
	return (true);
}

uint32_t
smlm_zephyr_line_lock(void)
{
	return (0);
}

void
smlm_zephyr_line_unlock(uint32_t before)
{
	(void)before;
}
