/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hardware that an I2C bus of the port has, as its driver (i2c.c) uses it:
 * one of the chip's two controllers, two pads and a time of the drivers' alarm.  A host
 * test of the driver has a model in place of this file.
 *
 * The RP2040's datasheet gives the controller (4.3) and the function of each pad
 * (2.19.2), and the RP2350 has the same registers and the same functions:
 * an even GPIO is a data line and the next one its clock, of controller 0 where the
 * even one is a multiple of 4 and of controller 1 otherwise.  A bus is named here
 * by the GPIO of its data line.
 */

#ifndef SMLM_RP2_I2C_BLOCK_H
#define	SMLM_RP2_I2C_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/i2c.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/resets.h"
#include "hardware/sync.h"

#include "chip_registers.h"
#include "core.h"
#include "i2c.h"
#include "i2c_pads.h"
#include "rp2.h"
#include "timer.h"

/* The entries of each of a controller's two queues: of commands and of replies. */
#define	I2C_BLOCK_DEPTH		16u

/*
 * The clock's low time and its period in cycles, at each of its speeds; and the time that
 * the data line holds behind a falling clock, 300 ns.  The longest spike that is filtered
 * out is a sixteenth of the low time.
 *
 * The controller makes the clock's low time of the low count, and of the high count
 * all that runs from a rising clock or from a start: the high time, and the times
 * before a repeated start and before a stop.  It has no first start sooner than the
 * low count behind its enabling, and what the driver does between two transfers
 * comes on top.
 *
 * At 400 kHz the bus asks for a longer low time than any that the high count makes.
 * At 100 kHz it asks for 4.7 us both low and before a repeated start, so each count
 * has half a period, 5 us.  The cycles that the controller adds to the high count
 * then leave room before a repeated start for the slowest rise of the clock, 1 us.
 */
enum {
	I2C_SLOW_PERIOD = SYS_CLK_HZ / SMLM_I2C_SLOW,
	I2C_FAST_PERIOD = SYS_CLK_HZ / SMLM_I2C_FAST,
#ifndef SMLM_RP2_SEED_SHORT_HIGH
	I2C_SLOW_LOW = I2C_SLOW_PERIOD / 2,
#else
	/* Seeded fault: the ratio of the fast speed at every speed. */
	I2C_SLOW_LOW = I2C_SLOW_PERIOD * 3 / 5,
#endif
	I2C_FAST_LOW = I2C_FAST_PERIOD * 3 / 5,
	I2C_HOLD = SYS_CLK_HZ * 3 / 10000000 + 1
};

static inline i2c_hw_t *
i2c_block_registers(uint32_t data)
{
	return ((i2c_hw_t *)(uintptr_t)(I2C0_BASE + SMLM_RP2_I2C_OF(data) *
	    (I2C1_BASE - I2C0_BASE)));
}

static inline uint32_t
i2c_block_reset_bit(uint32_t data)
{
	return (RESETS_RESET_I2C0_BITS << SMLM_RP2_I2C_OF(data));
}

static inline uint32_t
i2c_block_line(uint32_t data)
{
	return (I2C0_IRQ + SMLM_RP2_I2C_OF(data));
}

/* Whether nothing holds any of these lines low, the pair's or one of it. */
static inline bool
i2c_block_high(uint32_t data, uint32_t lines)
{
	return ((smlm_chip_pad_levels() >> data & lines) == lines);
}

/*
 * Between two transfers the controller is held in reset, so it drives neither line
 * and raises no interrupt.  begin takes it out for one transfer with the part of
 * this address at a clock of so many hertz; the wait is the chip's, some cycles.
 */
static inline void
i2c_block_begin(uint32_t data, uint32_t address, uint32_t hz)
{
	const bool fast = hz >= SMLM_I2C_FAST;
	const uint32_t low = fast ? I2C_FAST_LOW : I2C_SLOW_LOW;
	const uint32_t period = fast ? I2C_FAST_PERIOD : I2C_SLOW_PERIOD;
	i2c_hw_t *const block = i2c_block_registers(data);

	hw_clear_bits(&resets_hw->reset, i2c_block_reset_bit(data));
	while ((resets_hw->reset_done & i2c_block_reset_bit(data)) == 0)
		;
	block->con = I2C_IC_CON_SPEED_VALUE_FAST << I2C_IC_CON_SPEED_LSB |
	    I2C_IC_CON_MASTER_MODE_BITS | I2C_IC_CON_IC_SLAVE_DISABLE_BITS |
	    I2C_IC_CON_IC_RESTART_EN_BITS;
	block->fs_scl_hcnt = period - low;
	block->fs_scl_lcnt = low;
	block->fs_spklen = low / 16;
	block->sda_hold = I2C_HOLD;
	block->tx_tl = I2C_BLOCK_DEPTH / 4;
	block->rx_tl = I2C_BLOCK_DEPTH / 2 - 1;
	block->tar = address;
	block->enable = I2C_IC_ENABLE_ENABLE_BITS;
}

/* The controller lets go of both lines at once, wherever the transfer is. */
static inline void
i2c_block_end(uint32_t data)
{
	smlm_core_line_off(i2c_block_line(data));
	hw_set_bits(&resets_hw->reset, i2c_block_reset_bit(data));
}

/* The interrupt's handler, from now to the end; run once though nothing happens. */
static inline void
i2c_block_attend(uint32_t data)
{
	smlm_core_line_unpend(i2c_block_line(data));
	smlm_core_line_on(i2c_block_line(data));
}

static inline void
i2c_block_pend(uint32_t data)
{
	smlm_core_line_pend(i2c_block_line(data));
}

/* Room for a command; the two commands; and whether every one has been begun. */
static inline bool
i2c_block_room(uint32_t data)
{
	return ((i2c_block_registers(data)->status & I2C_IC_STATUS_TFNF_BITS) !=
	    0);
}

static inline void
i2c_block_send(uint32_t data, uint8_t byte, bool last)
{
	i2c_block_registers(data)->data_cmd =
	    (last ? I2C_IC_DATA_CMD_STOP_BITS : 0) | byte;
}

static inline void
i2c_block_ask(uint32_t data, bool restart, bool last)
{
	i2c_block_registers(data)->data_cmd = I2C_IC_DATA_CMD_CMD_BITS |
	    (restart ? I2C_IC_DATA_CMD_RESTART_BITS : 0) |
	    (last ? I2C_IC_DATA_CMD_STOP_BITS : 0);
}

static inline bool
i2c_block_empty(uint32_t data)
{
	return ((i2c_block_registers(data)->status & I2C_IC_STATUS_TFE_BITS) != 0);
}

/* The bytes that have arrived and wait, and the first of them. */
static inline uint32_t
i2c_block_arrived(uint32_t data)
{
	return (i2c_block_registers(data)->rxflr);
}

static inline uint8_t
i2c_block_take(uint32_t data)
{
	return ((uint8_t)i2c_block_registers(data)->data_cmd);
}

/*
 * What has happened: the controller gave the transfer up, which it ends with a stop
 * where it has the bus, and whether for want of an acknowledgment; and a stop on
 * the wire, told once.
 */
static inline bool
i2c_block_gave_up(uint32_t data)
{
	return ((i2c_block_registers(data)->raw_intr_stat &
	    I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS) != 0);
}

static inline bool
i2c_block_unacknowledged(uint32_t data)
{
	return ((i2c_block_registers(data)->tx_abrt_source &
	    (I2C_IC_TX_ABRT_SOURCE_ABRT_7B_ADDR_NOACK_BITS |
	    I2C_IC_TX_ABRT_SOURCE_ABRT_TXDATA_NOACK_BITS)) != 0);
}

static inline bool
i2c_block_stopped(uint32_t data)
{
	i2c_hw_t *const block = i2c_block_registers(data);

	if ((block->raw_intr_stat & I2C_IC_RAW_INTR_STAT_STOP_DET_BITS) == 0)
		return (false);
	(void)block->clr_stop_det;
	return (true);
}

/*
 * What interrupts: a stop and, while the transfer goes on, that it was given up and
 * half a queue of replies; and few commands left, where there are more to hand on.
 */
static inline void
i2c_block_listen(uint32_t data, bool goes_on, bool more)
{
	i2c_block_registers(data)->intr_mask = I2C_IC_INTR_MASK_M_STOP_DET_BITS |
	    (goes_on ? I2C_IC_INTR_MASK_M_TX_ABRT_BITS |
	    I2C_IC_INTR_MASK_M_RX_FULL_BITS : 0) |
	    (more ? I2C_IC_INTR_MASK_M_TX_EMPTY_BITS : 0);
}

/* Asks for a stop behind the byte that is on the wire. */
static inline void
i2c_block_abort(uint32_t data)
{
	hw_set_bits(&i2c_block_registers(data)->enable, I2C_IC_ENABLE_ABORT_BITS);
}

/*
 * The clock line held low, or let go of, over the controller's head.  The number
 * that selects a pad's I2C function is one for every pad and controller.
 */
static inline void
i2c_block_clock(uint32_t data, bool low)
{
	io_bank0_hw->io[data + 1].ctrl =
	    IO_BANK0_GPIO3_CTRL_FUNCSEL_VALUE_I2C1_SCL <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB |
	    (low ? IO_BANK0_GPIO0_CTRL_OEOVER_VALUE_ENABLE <<
	    IO_BANK0_GPIO0_CTRL_OEOVER_LSB |
	    IO_BANK0_GPIO0_CTRL_OUTOVER_VALUE_LOW <<
	    IO_BANK0_GPIO0_CTRL_OUTOVER_LSB : 0);
}

/* The bus as a user of the drivers' alarm. */
static void
i2c_block_called(smlm_rp2_user_t *user, smlm_rp2_why_t why)
{
	(void)user;
	if (why == SMLM_RP2_TIME_HAS_COME)
		smlm_rp2_bus_due();
	else
		smlm_rp2_bus_ends();
}
static smlm_rp2_user_t i2c_block_user = { .call = i2c_block_called };

/* The two pads become the bus's, with the pull-ups of the pads on. */
static inline void
i2c_block_claim(uint32_t data)
{
	smlm_rp2_shared_join(&i2c_block_user);
	i2c_block_end(data);
	for (uint32_t pad = data; pad <= data + 1; pad++) {
		pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_IE_BITS |
		    PADS_BANK0_GPIO0_SCHMITT_BITS | PADS_BANK0_GPIO0_PUE_BITS |
		    PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
		io_bank0_hw->io[pad].ctrl =
		    IO_BANK0_GPIO3_CTRL_FUNCSEL_VALUE_I2C1_SCL <<
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	}
}

/* Whether the pad is a controller's. */
static inline bool
i2c_block_given(uint32_t pad)
{
	return ((io_bank0_hw->io[pad].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB ==
	    IO_BANK0_GPIO3_CTRL_FUNCSEL_VALUE_I2C1_SCL);
}

/* The time that the bus is called at, in place of the one before. */
static inline void
i2c_block_alarm(uint64_t at)
{
	smlm_rp2_shared_alarm(&i2c_block_user, at);
}

#endif /* !SMLM_RP2_I2C_BLOCK_H */
