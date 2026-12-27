/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the micro:bit V2's devicetree and kernel must be for the port, and how its
 * chip, an nRF52833, starts and restarts.
 */

#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "board.h"
#include "nrf52_start.h"
#include "smlm_zephyr_ready.h"

/*
 * A tick is one of the counter that counts while the chip sleeps: a faster
 * kernel would name times that the counter cannot tell apart.
 */
BUILD_ASSERT(CONFIG_SYS_CLOCK_TICKS_PER_SEC ==
    DT_PROP(DT_NODELABEL(rtc1), clock_frequency), "the kernel's tick");

#define	PORT(n)		DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), ports, n)
BUILD_ASSERT(DT_PROP_LEN(DT_PATH(zephyr_user), ports) == 2 &&
    DT_PROP(PORT(0), port) == 0 && DT_PROP(PORT(1), port) == 1 &&
    SMLM_ZEPHYR_PADS == 32 + DT_PROP(PORT(1), ngpios), "the devicetree's ports");

/* P8 and P9 are the pads of an NFC antenna until the chip is told otherwise. */
BUILD_ASSERT(DT_PROP(DT_NODELABEL(uicr), nfct_pins_as_gpios),
    "the antenna's pads as pins");

/*
 * The line has no wires that hold a sender back, so a timer counts what comes: a
 * character may fall between the end of a silence and the handler that sees it.
 */
BUILD_ASSERT(DT_NODE_HAS_PROP(DT_NODELABEL(smlm_console), timer),
    "the console's timer");

/* The interface chip installs a firmware over erased flash, so no start clears it. */
smlm_zephyr_start_t
smlm_zephyr_board_start(void)
{
	return (nrf52_start_of(nrf52_take_reasons()));
}

void
smlm_zephyr_restart(void)
{
	smlm_zephyr_reset_now();
}
