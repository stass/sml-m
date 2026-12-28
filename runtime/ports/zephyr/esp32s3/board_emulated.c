/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the chip's emulated board, which has nothing wired to it: no device of
 * any kind, so a program that asks for one is refused by its name.
 */

#include "pins.h"
#include "smlm_zephyr_ready.h"

const smlm_board_t	smlm_board = { .device_count = 0 };

void
smlm_zephyr_start_parts(void)
{
}
