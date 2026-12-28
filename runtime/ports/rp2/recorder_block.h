/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The part of the chip that the recorder of timed pulses has, as its driver
 * (recorder.c) uses it: the programmable I/O block that the chip's file names, three of
 * its state machines, the first of its interrupts, and a DMA channel.  A host test of the
 * driver has a model in place of this file.
 *
 * The RP2040's datasheet gives the state machines' configuration (3.5 and 3.7), the
 * instructions that a machine is handed while it does not run (3.5.7), what of a pad
 * the block keeps, whichever machine wrote it (3.5.6), and the DMA channel's registers
 * (2.5.7), of which a count of 0 starts nothing (2.5.2.1).
 */

#ifndef SMLM_RP2_RECORDER_BLOCK_H
#define	SMLM_RP2_RECORDER_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/sync.h"

#include "chip_registers.h"
#include "core.h"
#include "dma_channels.h"
#include "state_machine.h"

#define	RECORDER_BLOCK	SMLM_CHIP_RECORDER_BLOCK

enum {
	RECORDER_LISTENER = 0,
	RECORDER_PLAYER = 1,
	RECORDER_GIVER = 2,	/* never runs; the pads come to the block by it */
	RECORDER_MACHINES,
	RECORDER_CHANNEL = SMLM_RP2_CHANNEL_RECORDER
};

/* The flag that interrupts. */
enum { RECORDER_END_FLAG = 0 };

#define	RECORDER_BOTH							\
	(1u << RECORDER_LISTENER | 1u << RECORDER_PLAYER)

/* The pad as the processor's: driven low, or let go with its pull-up on. */
static inline void
recorder_block_rest(uint32_t pad, bool driven)
{
	smlm_chip_set_pad(pad, false);
	if (driven)
		smlm_chip_drive_pad(pad);
	else
		smlm_chip_leave_pad(pad);
	io_bank0_hw->io[pad].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	pads_bank0_hw->io[pad] = driven ? SMLM_CHIP_PAD_REST :
	    (SMLM_CHIP_PAD_REST & ~PADS_BANK0_GPIO0_PDE_BITS) |
	    PADS_BANK0_GPIO0_IE_BITS | PADS_BANK0_GPIO0_PUE_BITS;
}

/*
 * Whether the block is set up: its interrupt is enabled last, and the reset that every
 * start of the firmware gives the block takes that away.
 */
static inline bool
recorder_block_is_set_up(void)
{
	return (RECORDER_BLOCK->inte0 != 0);
}

/*
 * The block with this program, whose two machines wait at these places for their first
 * word, with as many cycles in a microsecond as stated.  A machine shifts a word out from
 * its low end, and sixteen bits that the listener takes in are an entry of its queue, in
 * the low half.  The channel takes the entries from there.
 */
static inline void
recorder_block_set_up(const uint16_t program[], uint32_t words, uint32_t cycles,
    uint32_t listener, uint32_t player)
{
	dma_channel_hw_t *const channel = &dma_hw->ch[RECORDER_CHANNEL];

	for (uint32_t i = 0; i < words; i++)
		RECORDER_BLOCK->instr_mem[i] = program[i];
	for (uint32_t i = 0; i < RECORDER_MACHINES; i++) {
		RECORDER_BLOCK->sm[i].clkdiv =
		    SYS_CLK_HZ / 1000000 / cycles << PIO_SM0_CLKDIV_INT_LSB;
		RECORDER_BLOCK->sm[i].shiftctrl = PIO_SM0_SHIFTCTRL_OUT_SHIFTDIR_BITS |
		    PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS |
		    16u << PIO_SM0_SHIFTCTRL_PUSH_THRESH_LSB;
		RECORDER_BLOCK->sm[i].pinctrl = 0;
	}
	RECORDER_BLOCK->sm[RECORDER_LISTENER].instr = listener;
	RECORDER_BLOCK->sm[RECORDER_PLAYER].instr = player;
	channel->read_addr =
	    (uint32_t)(uintptr_t)&RECORDER_BLOCK->rxf[RECORDER_LISTENER];
	channel->al1_ctrl =
	    SMLM_CHIP_RECORDER_REQUEST << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    RECORDER_CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_HALFWORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_EN_BITS;
	RECORDER_BLOCK->inte0 = 1u << (PIO_IRQ0_INTE_SM0_LSB + RECORDER_END_FLAG);
}

/* The fields for a pad have five bits. */
static_assert(SMLM_CHIP_PADS <= 32, "pads that a machine can name");

/* The one pad of a machine, whose side pin is its level, or whether it is driven. */
static inline uint32_t
recorder_block_side(uint32_t pad)
{
	return (1u << PIO_SM0_PINCTRL_SIDESET_COUNT_LSB |
	    pad << PIO_SM0_PINCTRL_SIDESET_BASE_LSB);
}

/*
 * The pad is the block's from here on, once the giver has executed two instructions that
 * set its level and its direction.  The giver has no side pin, which each of the two would
 * write as well, before what it sets; and a machine that has played would write the pad
 * with the side pin of its last line.
 */
static inline void
recorder_block_give(uint32_t pad, uint32_t level, uint32_t direction)
{
	pio_sm_hw_t *const machine = &RECORDER_BLOCK->sm[RECORDER_GIVER];

	machine->pinctrl = 1u << PIO_SM0_PINCTRL_SET_COUNT_LSB |
	    pad << PIO_SM0_PINCTRL_SET_BASE_LSB;
	machine->instr = level;
	machine->instr = direction;
	io_bank0_hw->io[pad].ctrl =
	    SMLM_CHIP_RECORDER_FUNCTION << IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
}

/*
 * What both machines have of a line: the pad that the listener looks at; whether the
 * player's side pin is whether its pad is driven, and not its level, where the listener
 * has no side pin; and the two places of the listener's end and beginning, of which the
 * player is never at the first.
 */
static inline uint32_t
recorder_block_line(uint32_t pad, bool directions, uint32_t end, uint32_t beginning)
{
	return (pad << PIO_SM0_EXECCTRL_JMP_PIN_LSB |
	    (directions ? PIO_SM0_EXECCTRL_SIDE_PINDIR_BITS : 0) |
	    end << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    beginning << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB);
}

/* The machines, which do not run, take a line. */
static inline void
recorder_block_take(uint32_t line, uint32_t side)
{
	RECORDER_BLOCK->sm[RECORDER_LISTENER].execctrl = line;
	RECORDER_BLOCK->sm[RECORDER_PLAYER].execctrl = line;
	RECORDER_BLOCK->sm[RECORDER_PLAYER].pinctrl = side;
}

/* A word into a machine's queue. */
static inline void
recorder_block_hand(uint32_t machine, uint32_t word)
{
	RECORDER_BLOCK->txf[machine] = word;
}

/*
 * The listener's next entries go to the room as they come, as many as stated, which may
 * be none.
 */
static inline void
recorder_block_carry(uint8_t *room, uint32_t count)
{
	dma_channel_hw_t *const channel = &dma_hw->ch[RECORDER_CHANNEL];

	channel->write_addr = (uint32_t)(uintptr_t)room;
	channel->al1_transfer_count_trig = count;
}

/* Whether an entry is still to come to the room; once none is, the room is read. */
static inline bool
recorder_block_carries(void)
{
	const bool carries = (dma_hw->ch[RECORDER_CHANNEL].ctrl_trig &
	    DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0;

	__dmb();
	return (carries);
}

/* Both machines start on one cycle, and the end's flag interrupts. */
static inline void
recorder_block_run(void)
{
	smlm_core_line_on(SMLM_CHIP_RECORDER_LINE);
	RECORDER_BLOCK->ctrl = RECORDER_BOTH << PIO_CTRL_CLKDIV_RESTART_LSB |
	    RECORDER_BOTH << PIO_CTRL_SM_ENABLE_LSB;
}

static inline bool
recorder_block_ended(void)
{
	return ((RECORDER_BLOCK->irq & 1u << RECORDER_END_FLAG) != 0);
}

/* No machine runs, each at the place where it waits, and nothing interrupts. */
static inline void
recorder_block_stop(void)
{
	RECORDER_BLOCK->ctrl = 0;
	smlm_core_line_off(SMLM_CHIP_RECORDER_LINE);
	RECORDER_BLOCK->irq = 1u << RECORDER_END_FLAG;
}

/* Whether a full queue has held the listener up in this turn, of which it is told once. */
static inline bool
recorder_block_stood_still(void)
{
	const uint32_t bit = 1u << (PIO_FDEBUG_RXSTALL_LSB + RECORDER_LISTENER);
	const bool stood = (RECORDER_BLOCK->fdebug & bit) != 0;

	RECORDER_BLOCK->fdebug = bit;
	return (stood);
}

#endif /* !SMLM_RP2_RECORDER_BLOCK_H */
