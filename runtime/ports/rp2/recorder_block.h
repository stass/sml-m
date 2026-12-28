/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The part of the chip that the recorder of timed pulses has, as its driver
 * (recorder.c) uses it: the second programmable I/O block, two of its state machines,
 * the first of its interrupts, and a DMA channel.  A host test of the driver has a
 * model in place of this file.
 *
 * The RP2040's datasheet gives the state machines' configuration (3.5 and 3.7), the
 * instructions that a machine is handed while it does not run (3.5.7), and the DMA
 * channel's registers (2.5.7).
 */

#ifndef SMLM_RP2_RECORDER_BLOCK_H
#define	SMLM_RP2_RECORDER_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/resets.h"
#include "hardware/sync.h"

#include "chip_registers.h"
#include "core.h"
#include "dma_channels.h"

/* The block, and what the chip calls its parts. */
#define	RECORDER_BLOCK		pio1_hw
#define	RECORDER_RESET		RESETS_RESET_PIO1_BITS
#define	RECORDER_PAD_FUNCTION	IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0
#define	RECORDER_REQUEST	DREQ_PIO1_RX0

static_assert(SMLM_CHIP_RECORDER_LINE == PIO1_IRQ_0, "the block's own line");

enum {
	RECORDER_LISTENER = 0,
	RECORDER_PLAYER = 1,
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
	    PADS_BANK0_GPIO0_PUE_BITS;
}

/* The block with this program, both machines stopped and as new. */
static inline void
recorder_block_prepare(const uint16_t program[], uint32_t words, uint32_t cycles)
{
	hw_clear_bits(&resets_hw->reset, RECORDER_RESET);
	while ((resets_hw->reset_done & RECORDER_RESET) == 0)
		continue;
	RECORDER_BLOCK->ctrl = RECORDER_BOTH << PIO_CTRL_SM_RESTART_LSB;
	for (uint32_t i = 0; i < words; i++)
		RECORDER_BLOCK->instr_mem[i] = program[i];
	RECORDER_BLOCK->irq = PIO_IRQ_BITS;
	RECORDER_BLOCK->fdebug = 1u << (PIO_FDEBUG_RXSTALL_LSB + RECORDER_LISTENER);
	for (uint32_t i = RECORDER_LISTENER; i <= RECORDER_PLAYER; i++)
		RECORDER_BLOCK->sm[i].clkdiv =
		    SYS_CLK_HZ / 1000000 / cycles << PIO_SM0_CLKDIV_INT_LSB;
}

/*
 * The listener looks at this pad, and goes from one place of the program back to
 * another.  Sixteen bits that it takes in are an entry of its queue, in the low half.
 */
static inline void
recorder_block_listener(uint32_t pad, uint32_t wrap_from, uint32_t wrap_to)
{
	pio_sm_hw_t *const machine = &RECORDER_BLOCK->sm[RECORDER_LISTENER];

	machine->execctrl = pad << PIO_SM0_EXECCTRL_JMP_PIN_LSB |
	    wrap_from << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    wrap_to << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	machine->shiftctrl = PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS |
	    16u << PIO_SM0_SHIFTCTRL_PUSH_THRESH_LSB;
	machine->pinctrl = 0;
}

/* The player's one pad, whose side pin is its level, or whether it is driven. */
static inline void
recorder_block_player(uint32_t pad, bool directions)
{
	pio_sm_hw_t *const machine = &RECORDER_BLOCK->sm[RECORDER_PLAYER];

	machine->execctrl = PIO_SM0_EXECCTRL_WRAP_TOP_BITS |
	    (directions ? PIO_SM0_EXECCTRL_SIDE_PINDIR_BITS : 0);
	machine->shiftctrl = 0;
	machine->pinctrl = 1u << PIO_SM0_PINCTRL_SIDESET_COUNT_LSB |
	    1u << PIO_SM0_PINCTRL_SET_COUNT_LSB |
	    pad << PIO_SM0_PINCTRL_SIDESET_BASE_LSB |
	    pad << PIO_SM0_PINCTRL_SET_BASE_LSB;
}

/* The pad is the block's from here on. */
static inline void
recorder_block_give(uint32_t pad)
{
	io_bank0_hw->io[pad].ctrl =
	    RECORDER_PAD_FUNCTION << IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
}

/* A word into a machine's queue, and an instruction that it executes at once. */
static inline void
recorder_block_hand(uint32_t machine, uint32_t word)
{
	RECORDER_BLOCK->txf[machine] = word;
}

static inline void
recorder_block_execute(uint32_t machine, uint32_t instruction)
{
	RECORDER_BLOCK->sm[machine].instr = instruction;
}

/* The listener's next entries go to the room as they come, as many as stated. */
static inline void
recorder_block_carry(uint16_t *room, uint32_t count)
{
	dma_channel_hw_t *const channel = &dma_hw->ch[RECORDER_CHANNEL];

	channel->read_addr =
	    (uint32_t)(uintptr_t)&RECORDER_BLOCK->rxf[RECORDER_LISTENER];
	channel->write_addr = (uint32_t)(uintptr_t)room;
	channel->transfer_count = count;
	channel->ctrl_trig =
	    RECORDER_REQUEST << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    RECORDER_CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_HALFWORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_EN_BITS;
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
	RECORDER_BLOCK->inte0 = 1u << (PIO_IRQ0_INTE_SM0_LSB + RECORDER_END_FLAG);
	smlm_core_line_on(SMLM_CHIP_RECORDER_LINE);
	RECORDER_BLOCK->ctrl = RECORDER_BOTH << PIO_CTRL_CLKDIV_RESTART_LSB |
	    RECORDER_BOTH << PIO_CTRL_SM_ENABLE_LSB;
}

static inline bool
recorder_block_ended(void)
{
	return ((RECORDER_BLOCK->irq & 1u << RECORDER_END_FLAG) != 0);
}

/* No machine runs, and nothing interrupts. */
static inline void
recorder_block_stop(void)
{
	RECORDER_BLOCK->ctrl = 0;
	smlm_core_line_off(SMLM_CHIP_RECORDER_LINE);
	RECORDER_BLOCK->irq = 1u << RECORDER_END_FLAG;
}

/* Whether a full queue has held the listener up in this turn. */
static inline bool
recorder_block_stood_still(void)
{
	return ((RECORDER_BLOCK->fdebug &
	    1u << (PIO_FDEBUG_RXSTALL_LSB + RECORDER_LISTENER)) != 0);
}

#endif /* !SMLM_RP2_RECORDER_BLOCK_H */
