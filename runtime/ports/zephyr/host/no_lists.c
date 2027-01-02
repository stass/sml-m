/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A unit of waves with lists, for what has a speaker in its table and never plays. */

#include <stdlib.h>

#include "smlm_zephyr.h"

void		smlm_zephyr_list_open(uint32_t pad)	{ (void)pad; abort(); }
bool		smlm_zephyr_list_stopped(void)		{ abort(); }
void		smlm_zephyr_list_stop(void)		{ abort(); }
uint32_t	smlm_zephyr_list_lock(void)		{ return (0); }
void		smlm_zephyr_list_unlock(uint32_t before)	{ (void)before; }

void
smlm_zephyr_list_send(uint32_t which, const uint16_t values[])
{
	(void)which;
	(void)values;
	abort();
}
