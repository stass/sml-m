/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * No pad that feels a finger and no row that measures light, for a test that links a board's
 * table and asks for none.
 */

#include <stdlib.h>

#include "light_port.h"
#include "touch_port.h"

void
smlm_touch_rest(uint32_t pin)
{
	(void)pin;
}

void
smlm_touch_pull(uint32_t pin)
{
	(void)pin;
	abort();
}

void
smlm_touch_let_go(uint32_t pin)
{
	(void)pin;
	abort();
}

bool
smlm_touch_is_up(uint32_t *time)
{
	(void)time;
	abort();
}

bool
smlm_touch_is_ready(void)
{
	abort();
}

void
smlm_touch_take_turns(bool takes)
{
	(void)takes;
}

uint32_t
smlm_touch_lock(void)
{
	return (0);
}

void
smlm_touch_unlock(uint32_t before)
{
	(void)before;
}

void
smlm_light_begin(uint32_t pin)
{
	(void)pin;
	abort();
}

bool
smlm_light_is_over(uint32_t *time)
{
	(void)time;
	abort();
}

void
smlm_light_forget(void)
{
}
