/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's block that sends a HUB75 panel's frames (hub75_block.h): a state machine of
 * the second programmable I/O block, and two DMA channels (hub75_list.h).
 *
 * The datasheet gives the state machine's instructions (11.4) and registers (11.7), and
 * the DMA's lists (12.6.9.2), its chains (12.6.3.2), its reports (12.6.3.3) and the
 * order of a stop (12.6.8.3, with the erratum E5).
 */

#include <stddef.h>

#include "hardware/clocks.h"
#include "hardware/pio_instructions.h"
#include "hardware/regs/dreq.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/pio.h"
#include "hardware/sync.h"

#include "core.h"
#include "hub75_block.h"
#include "panel_lines.h"
#include "rp2.h"

/* The color LEDs' generators have the first block and the channels before these. */
enum {
	MACHINE = 0,
	SENDING = SMLM_HUB75_CHANNEL,
	READING = SENDING + 1,
};
#define	PANEL_PIO	pio1_hw
#define	BOTH		(1u << SENDING | 1u << READING)

/*
 * A clock of the panel: the lines change while the clock is low, and the panel takes
 * them as it rises.  In cycles of the processor's clock, so that no clock varies.
 */
enum { LOW_CYCLES = 7, HIGH_CYCLES = 8 };
static_assert(SYS_CLK_HZ / (LOW_CYCLES + HIGH_CYCLES) == SMLM_HUB75_CLOCK_HZ,
    "the panel's clock");

#define	CONTROL(field)	DMA_CH0_CTRL_TRIG_##field##_BITS
#define	WORDS		(DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<		\
			DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB)
#define	PACED_BY(what)	((uint32_t)(what) << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB)
#define	UNPACED		PACED_BY(DMA_CH0_CTRL_TRIG_TREQ_SEL_VALUE_PERMANENT)
#define	THEN(channel)	((uint32_t)(channel) << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB)

/*
 * The reading channel's settings but for its being on: its writes stay in the sending
 * one's four registers, of which the last one triggers.  And the sending one's when it is
 * off, of the size that its every transfer has.  Each leads to no other channel, and
 * clears its record of errors.
 */
#define	NO_ERRORS	(CONTROL(READ_ERROR) | CONTROL(WRITE_ERROR))
#define	READS		(WORDS | UNPACED | CONTROL(INCR_READ) |			\
			CONTROL(INCR_WRITE) | CONTROL(RING_SEL) |		\
			4u << DMA_CH0_CTRL_TRIG_RING_SIZE_LSB |			\
			THEN(READING) | CONTROL(IRQ_QUIET) | NO_ERRORS)
#define	SENDS_NONE	(WORDS | CONTROL(INCR_READ) |				\
			PACED_BY(DREQ_PIO1_TX0 + MACHINE) | THEN(SENDING) |	\
			CONTROL(IRQ_QUIET) | NO_ERRORS)
static_assert(sizeof(smlm_hub75_transfer_t) == 1u << 4, "the ring's bytes");

static_assert(SMLM_HUB75_RED == 1 << SMLM_PANEL_RED &&
    SMLM_HUB75_ADDRESS_SHIFT == SMLM_PANEL_ADDRESS &&
    SMLM_HUB75_LATCH == 1 << SMLM_PANEL_LATCH &&
    SMLM_HUB75_DARK == 1 << SMLM_PANEL_DARK, "bit i is the line on pad i");

/* The most readings of a stop, some hundred times what a transfer in flight takes. */
#define	REST_LIMIT	1000u

/* A place in memory, as a register of the DMA has it. */
static uint32_t
address(const volatile void *place)
{
	return ((uint32_t)(uintptr_t)place);
}

static_assert(sizeof(smlm_hub75_transfer_t) == 4 * sizeof(uint32_t) &&
    offsetof(dma_channel_hw_t, ctrl_trig) == 3 * sizeof(uint32_t),
    "a transfer is the channel's four registers, the last of which triggers");

/* The end of a plane is not reported, and that of the link is. */
void
smlm_hub75_block_plane(smlm_hub75_list_t *list, uint32_t place,
    const uint16_t *words)
{
	static_assert(SMLM_HUB75_PLANE_WORDS % 2 == 0, "two in a word of the DMA");

	list->planes[place] = (smlm_hub75_transfer_t){
		.from = words,
		.to = &PANEL_PIO->txf[MACHINE],
		.count = SMLM_HUB75_PLANE_WORDS / 2,
		.control = CONTROL(EN) | WORDS | CONTROL(INCR_READ) |
		    PACED_BY(DREQ_PIO1_TX0 + MACHINE) | THEN(READING) |
		    CONTROL(IRQ_QUIET),
	};
	list->link = (smlm_hub75_transfer_t){
		.from = &list->next,
		.to = &dma_hw->ch[READING].read_addr,
		.count = 1,
		.control = CONTROL(EN) | WORDS | UNPACED | THEN(READING),
	};
}

void
smlm_hub75_block_link(smlm_hub75_list_t *list, const smlm_hub75_list_t *next)
{
	atomic_store(&list->next, next->planes);
}

/* The state machine from its start, whatever its registers held, waiting for words. */
static void
start_machine(void)
{
	pio_sm_hw_t *const sm = &PANEL_PIO->sm[MACHINE];

	hw_clear_bits(&PANEL_PIO->ctrl, PIO_CTRL_SM_ENABLE_BITS);
	PANEL_PIO->gpiobase = 0;
	PANEL_PIO->instr_mem[0] = pio_encode_out(pio_pins, 16) |
	    pio_encode_sideset(1, 0) | pio_encode_delay(LOW_CYCLES - 1);
	PANEL_PIO->instr_mem[1] = pio_encode_nop() |
	    pio_encode_sideset(1, 1) | pio_encode_delay(HIGH_CYCLES - 1);
	sm->clkdiv = 1u << PIO_SM0_CLKDIV_INT_LSB;
	sm->execctrl = 1u << PIO_SM0_EXECCTRL_WRAP_TOP_LSB;
	/* The low halfword first, and a new word after both; 32 is 0. */
	sm->shiftctrl = PIO_SM0_SHIFTCTRL_FJOIN_TX_BITS |
	    PIO_SM0_SHIFTCTRL_AUTOPULL_BITS | PIO_SM0_SHIFTCTRL_OUT_SHIFTDIR_BITS;
	sm->pinctrl = 1u << PIO_SM0_PINCTRL_SIDESET_COUNT_LSB |
	    SMLM_PANEL_CLOCK << PIO_SM0_PINCTRL_SIDESET_BASE_LSB |
	    SMLM_PANEL_LINES << PIO_SM0_PINCTRL_OUT_COUNT_LSB;
	hw_set_bits(&PANEL_PIO->ctrl, 1u << (PIO_CTRL_SM_RESTART_LSB + MACHINE) |
	    1u << (PIO_CTRL_CLKDIV_RESTART_LSB + MACHINE));
	/* Low before they are outputs, and outputs before the pads are its. */
	sm->instr = pio_encode_mov(pio_pins, pio_null);
	sm->instr = pio_encode_mov_not(pio_pindirs_mov, pio_null);
	sm->instr = pio_encode_jmp(0);
	for (uint32_t pad = 0; pad < SMLM_PANEL_DARK; pad++)
		smlm_chip_connect_pad(pad,
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0);
	hw_set_bits(&PANEL_PIO->ctrl, 1u << (PIO_CTRL_SM_ENABLE_LSB + MACHINE));
}

void
smlm_hub75_block_start(const smlm_hub75_list_t *list)
{
	dma_channel_hw_t *const reading = &dma_hw->ch[READING];

	smlm_panel_hold_dark();
	start_machine();
	dma_hw->ch[SENDING].al1_ctrl = SENDS_NONE;
	/* Any write: the channel counts the queue's room from its start again. */
	dma_debug_hw->ch[SENDING].dbg_ctdreq = 0;
	/* The lists and their words are in memory before the DMA reads them. */
	__dmb();
	reading->read_addr = address(list->planes);
	reading->write_addr = address(&dma_hw->ch[SENDING].read_addr);
	reading->transfer_count = sizeof(smlm_hub75_transfer_t) / sizeof(uint32_t);
	reading->ctrl_trig = READS | CONTROL(EN);
	smlm_core_line_on(DMA_IRQ_0);
}

void
smlm_hub75_block_light(void)
{
	smlm_chip_connect_pad(SMLM_PANEL_DARK,
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO1_0);
}

void
smlm_hub75_block_dark(void)
{
	smlm_chip_connect_pad(SMLM_PANEL_DARK,
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0);
}

/*
 * A list goes on while either channel is on: in the moment between the end of one and the
 * trigger of the other, neither is busy.
 */
bool
smlm_rp2_panel_rests(void)
{
	return (((dma_hw->ch[READING].al1_ctrl | dma_hw->ch[SENDING].al1_ctrl) &
	    (CONTROL(EN) | CONTROL(BUSY))) == 0);
}

/*
 * The reading channel may be in the middle of a transfer that it hands over, whose
 * last word turns the sending channel on again after it was turned off here.  The
 * reading channel writes nothing once it has come to rest, so a second pass finds
 * both off.
 */
static uint32_t
rest_channels(void)
{
	uint32_t readings = 0;

	do {
		dma_hw->ch[READING].al1_ctrl = READS;
		dma_hw->ch[SENDING].al1_ctrl = SENDS_NONE;
		dma_hw->abort = BOTH;
#ifdef SMLM_HUB75_SEED_STOP_UNCONFIRMED
		/* The seed: a stop that returns while a channel may be busy. */
		return (0);
#endif
		do {
			if (++readings > REST_LIMIT)
				smlm_rp2_force_reset();
		} while ((dma_hw->abort & BOTH) != 0);
#ifdef SMLM_HUB75_SEED_ONE_PASS
		/* The seed: a sending channel that was turned on again. */
		return (readings);
#endif
	} while (!smlm_rp2_panel_rests());
	return (readings);
}

uint32_t
smlm_hub75_block_stop(void)
{
	pio_sm_hw_t *const sm = &PANEL_PIO->sm[MACHINE];
	uint32_t readings;

	smlm_hub75_block_dark();
	readings = rest_channels();
	hw_clear_bits(&PANEL_PIO->ctrl, 1u << (PIO_CTRL_SM_ENABLE_LSB + MACHINE));
	/* A change of how the queues are joined empties them. */
	hw_xor_bits(&sm->shiftctrl, PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS);
	hw_xor_bits(&sm->shiftctrl, PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS);
	smlm_core_line_off(DMA_IRQ_0);
	dma_hw->intr = BOTH;
	for (uint32_t pad = 0; pad < SMLM_PANEL_DARK; pad++) {
		smlm_chip_leave_pad(pad);
		smlm_chip_connect_pad(pad,
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0);
	}
	return (readings);
}

/*
 * A channel's one interrupt is for an end and for an error, so an error interrupts only
 * with the reports; without them the look finds a list that stands still.
 */
void
smlm_hub75_block_report(bool interrupts)
{
	if (interrupts)
		hw_set_bits(&dma_hw->inte0, BOTH);
	else
		hw_clear_bits(&dma_hw->inte0, BOTH);
}

/*
 * Only a link's end is reported.  The reading channel's place is live and no record
 * of that end.  Inside the list it is proof: the DMA took a transfer of it already.  At
 * its beginning it may be the end of what lies before it in memory.
 */
smlm_hub75_end_t
smlm_hub75_block_ended(const smlm_hub75_list_t *list)
{
	uint32_t place;

	if (smlm_hub75_block_failed() || (dma_hw->intr & 1u << SENDING) == 0)
		return (SMLM_HUB75_NO_END);
	dma_hw->intr = 1u << SENDING;
	place = dma_hw->ch[READING].read_addr;
	return (place > address(list->planes) && place <= address(&list->link) ?
	    SMLM_HUB75_END_IN : SMLM_HUB75_END);
}

/* The record stays until a stop or a start clears it. */
bool
smlm_hub75_block_failed(void)
{
	return (((dma_hw->ch[READING].al1_ctrl | dma_hw->ch[SENDING].al1_ctrl) &
	    CONTROL(AHB_ERROR)) != 0);
}
