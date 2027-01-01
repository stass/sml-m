/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The two contacts by which the cutting board (cut_board.c) has the Pico's supply: GP16,
 * which holds the Pico's 3V3_EN low or lets it go, and GP26, where its 3.3 V is measured.
 * The played rig has a model in place of this file.
 *
 * The Pico holds 3V3_EN high by a resistor up to its supply of about 5 V, which GP16 may
 * see while this board has its own 3.3 V and must never drive.  So the pad is low or
 * nothing, with its input off and no pull.
 *
 * GP0, which sends to the Pico, is given to the line only while it sends.  It too has no
 * pull: a pull-down would hold the Pico's pull-up at a level that is neither low nor high,
 * and a pull-up would feed a Pico without power.
 */

#ifndef SMLM_RP2_CUT_BOARD_BLOCK_H
#define	SMLM_RP2_CUT_BOARD_BLOCK_H

#include <stdint.h>

#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"

#include "analog.h"
#include "board.h"

enum {
	BOARD_SENDS = 0,
	BOARD_ENABLE = 16,
	BOARD_SUPPLY = 0,		/* the converter's input at GP26 */
	BOARD_FULL_MV = 3300,
};

static inline void
board_block_cut(void)
{
	sio_hw->gpio_oe_set = 1u << BOARD_ENABLE;
}

static inline void
board_block_let_go(void)
{
	sio_hw->gpio_oe_clr = 1u << BOARD_ENABLE;
}

static inline void
board_block_begin(void)
{
	board_block_let_go();
	sio_hw->gpio_clr = 1u << BOARD_ENABLE;
	pads_bank0_hw->io[BOARD_ENABLE] = PADS_BANK0_GPIO0_DRIVE_VALUE_4MA <<
	    PADS_BANK0_GPIO0_DRIVE_LSB;
	pads_bank0_hw->io[BOARD_SENDS] = PADS_BANK0_GPIO0_DRIVE_VALUE_4MA <<
	    PADS_BANK0_GPIO0_DRIVE_LSB;
	io_bank0_hw->io[BOARD_ENABLE].ctrl =
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	smlm_analog_claim(BOARD_SUPPLY);
}

/* A conversion that failed reads as a supply that is there, and the next one tells. */
static inline uint32_t
board_block_supply_mv(void)
{
	uint32_t count = 0;

	if (!smlm_rp2_converted(BOARD_SUPPLY, &count))
		return (BOARD_FULL_MV);
	return (count * BOARD_FULL_MV / smlm_analog_greatest);
}

#endif /* !SMLM_RP2_CUT_BOARD_BLOCK_H */
