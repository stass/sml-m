/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The doorbell and the idle of board_idle.h. */

#include <stdbool.h>

#include "board_idle.h"
#include "smlm_zephyr.h"

static bool rung;

void
board_idle_rung(void)
{
	rung = true;
}

void
smlm_zephyr_doorbell_clear(void)
{
	rung = false;
}

/* A ring that ends the idle is taken by it. */
void
smlm_zephyr_idle_until(uint64_t wake)
{
	while (smlm_zephyr_now() < wake)
		if (rung) {
			rung = false;
			return;
		}
}
