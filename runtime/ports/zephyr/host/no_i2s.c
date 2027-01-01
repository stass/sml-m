/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A speaker to which nothing is ever sent, for a test that links a board's table: no program of
 * the test plays a sound.
 */

#include <stdlib.h>

#include "smlm_zephyr.h"

uint32_t	smlm_zephyr_i2s_lock(void)		{ return (0); }
void		smlm_zephyr_i2s_unlock(uint32_t before)	{ (void)before; }
bool		smlm_zephyr_i2s_stopped(void)		{ abort(); }
void		smlm_zephyr_i2s_send(const uint32_t frames[])	{ (void)frames; abort(); }
void		smlm_zephyr_i2s_stop(void)		{ abort(); }

void
smlm_zephyr_i2s_open(uint32_t clock, uint32_t word, uint32_t data)
{
	(void)clock;
	(void)word;
	(void)data;
	abort();
}
