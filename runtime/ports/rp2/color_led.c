/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's generators of a color LED's signal (generator.h): each a state
 * machine of the first programmable I/O block, which a DMA channel hands the
 * frame of a strip's place, and which raises the generator's interrupt once the
 * frame is out and the line has rested.  A pixel is a word, its first byte
 * highest.  From a start to that interrupt the channel may read the place, and
 * after it not: the channel has handed over its last word before the machine
 * counts the frame's last bit.
 *
 * The datasheet gives the state machine's instructions (3.4), its shift
 * registers and their refill (3.5.4) and its registers (3.7), and the DMA
 * channel's (2.5).
 */

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/sync.h"

#include "chip_registers.h"
#include "core.h"
#include "dma_channels.h"
#include "generator.h"
#include "rp2.h"
#include "state_machine.h"

/*
 * The times of the signal in the state machine's cycles, each a whole count of
 * the processor's, so that no pulse varies.  Every bit is high for SURE cycles
 * and low for REST, and between them for VALUE cycles what it says; a pass of
 * the latch's loop is PASS cycles.
 */
enum {
#ifndef SMLM_RP2_SEED_FAST_PULSES
	DIVIDER = SYS_CLK_HZ / 12500000,
#else
	/*
	 * Seeded fault: a 1 that is high for less than its least time, by a divider of
	 * 8 at 125 MHz and of 9 at 150.
	 */
	DIVIDER = SYS_CLK_HZ / 15500000,
#endif
	CYCLE_NS = DIVIDER * 1000 / (SYS_CLK_HZ / 1000000),
	SURE = 5,
	VALUE = 5,
	REST = 6,
	PASS = 32,
#ifndef SMLM_RP2_SEED_SHORT_LATCH
	PASSES = SMLM_COLOR_LED_LATCH_NS / (PASS * CYCLE_NS) + 1,
#else
	/* Seeded fault: a report while the line still has to rest. */
	PASSES = 2,
#endif
};
static_assert(DIVIDER * 1000 % (SYS_CLK_HZ / 1000000) == 0,
    "a cycle of whole nanoseconds");
#ifndef SMLM_RP2_SEED_FAST_PULSES
static_assert(
    SMLM_COLOR_LED_WITHIN(SURE * CYCLE_NS, SMLM_COLOR_LED_ZERO_HIGH_NS) &&
    SMLM_COLOR_LED_WITHIN((VALUE + REST) * CYCLE_NS,
    SMLM_COLOR_LED_ZERO_LOW_NS) &&
    SMLM_COLOR_LED_WITHIN((SURE + VALUE) * CYCLE_NS,
    SMLM_COLOR_LED_ONE_HIGH_NS) &&
    SMLM_COLOR_LED_WITHIN(REST * CYCLE_NS, SMLM_COLOR_LED_ONE_LOW_NS),
    "each pulse within the LEDs' tolerance");
#endif

/*
 * The program, which the machines share.  A frame's head is its bits less one
 * and the latch's passes less one, a halfword each, and the machine waits for
 * it with the line low.  So does it for each bit: a word that came late would
 * lengthen a low time and no pulse.
 */
enum { FRAME = 0, BIT = 2, LATCH = 8, LAST = 9 };
static const uint16_t program[] = {
	[FRAME] = OUT(Y, 16),
	OUT(SHIFT_IN, 16),
	[BIT] = OUT(X, 1),
	SET(PINS, 1) | TAKING(SURE),
	MOVE(PINS, X) | TAKING(VALUE),
	SET(PINS, 0) | TAKING(REST - 2),
	JUMP_Y_DOWN(BIT),
	MOVE(X, SHIFT_IN),
	[LATCH] = JUMP_X_DOWN(LATCH) | TAKING(PASS),
	[LAST] = RAISE_OWN,
};
static_assert(sizeof(program) == (LAST + 1) * sizeof(program[0]),
    "the program's last place");

#define	MACHINE(machine)	(1u << (PIO_CTRL_SM_ENABLE_LSB + (machine)))
#define	RESTART(machine)						\
	(1u << (PIO_CTRL_SM_RESTART_LSB + (machine)) |			\
	1u << (PIO_CTRL_CLKDIV_RESTART_LSB + (machine)))
#define	LINE(machine)		(PIO0_IRQ_0 + (machine))

/* A machine's channel has its number. */
static_assert(SMLM_RP2_CHANNEL_GENERATOR_0 == 0 && SMLM_RP2_CHANNEL_GENERATOR_1 == 1,
    "the channel of each machine");

/* The generator whose frame each machine sends. */
static smlm_color_led_generator_t *sending[SMLM_RP2_GENERATORS];

static const smlm_rp2_generator_t *
port_of(const smlm_color_led_generator_t *generator)
{
	return (generator->port);
}

static void
wire_store(const smlm_color_led_generator_t *generator, void *place,
    uint32_t pixel, uint32_t wire)
{
	smlm_rp2_place_t *const to = place;

	(void)generator;
	to->pixels[pixel] = wire;
}

static void
wire_off(const smlm_color_led_generator_t *generator, void *place)
{
	smlm_rp2_place_t *const to = place;

#ifndef SMLM_RP2_SEED_LONGEST_CLEARED
	const uint32_t count = generator->pixels;
#else
	/* Seeded fault: cleared by the longest strip that a generator takes. */
	const uint32_t count = 512;

	(void)generator;
#endif

	for (uint32_t i = 0; i < count; i++)
		to->pixels[i] = 0;
}

/*
 * The machine from its start on this pad, whatever its registers held.  It is
 * waiting for a frame, or has never run.
 */
static void
prepare(uint32_t machine, uint32_t pin, uint32_t bits)
{
	pio_sm_hw_t *const sm = &pio0_hw->sm[machine];

	hw_clear_bits(&pio0_hw->ctrl, MACHINE(machine));
	if ((pio0_hw->ctrl & PIO_CTRL_SM_ENABLE_BITS) == 0)
		for (uint32_t i = 0; i <= LAST; i++)
			pio0_hw->instr_mem[i] = program[i];
	sm->clkdiv = (uint32_t)DIVIDER << PIO_SM0_CLKDIV_INT_LSB;
	sm->execctrl = LAST << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    FRAME << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	/* The high bit first, and a new word after each pixel's bits; 32 is 0. */
	sm->shiftctrl = PIO_SM0_SHIFTCTRL_FJOIN_TX_BITS |
	    PIO_SM0_SHIFTCTRL_AUTOPULL_BITS |
	    (bits % 32) << PIO_SM0_SHIFTCTRL_PULL_THRESH_LSB;
	sm->pinctrl = 1u << PIO_SM0_PINCTRL_SET_COUNT_LSB |
	    1u << PIO_SM0_PINCTRL_OUT_COUNT_LSB |
	    pin << PIO_SM0_PINCTRL_SET_BASE_LSB |
	    pin << PIO_SM0_PINCTRL_OUT_BASE_LSB;
	hw_set_bits(&pio0_hw->ctrl, RESTART(machine));
	/* Low before it is an output, and an output before the pad is its. */
	sm->instr = SET(PINS, 0);
	sm->instr = SET(DIRECTIONS, 1);
	sm->instr = JUMP(FRAME);
	/* Its input on, by which the level of a line that is driven can be read. */
	pads_bank0_hw->io[pin] = SMLM_CHIP_PAD_REST | PADS_BANK0_GPIO0_IE_BITS;
	io_bank0_hw->io[pin].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO0_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	hw_set_bits(&pio0_hw->ctrl, MACHINE(machine));
}

static void
wire_start(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	smlm_rp2_place_t *const from = place;
	const uint32_t machine = port_of(generator)->machine;
	const uint32_t pixels = generator->pixels;
	dma_channel_hw_t *const channel = &dma_hw->ch[machine];

	prepare(machine, generator->pin, 8 * bytes);
	sending[machine] = generator;
	pio0_hw->irq = 1u << machine;
	pio0_hw->irq_ctrl[machine].inte = PIO_IRQ0_INTE_SM0_BITS << machine;
	smlm_core_line_on(LINE(machine));

	from->head = (8 * bytes * pixels - 1) << 16 | (PASSES - 1);
	/* The frame is in memory before the channel reads it. */
	__dmb();
	channel->read_addr = (uint32_t)(uintptr_t)&from->head;
	channel->write_addr = (uint32_t)(uintptr_t)&pio0_hw->txf[machine];
	channel->transfer_count = 1 + pixels;
	channel->ctrl_trig =
	    (DREQ_PIO0_TX0 + machine) << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    machine << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_READ_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_EN_BITS;
}

/* The LEDs keep their colors, so they are sent the frame. */
static bool
wire_darken(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	wire_start(generator, place, bytes);
	return (true);
}

const smlm_color_led_functions_t smlm_rp2_generator_functions = {
	.store = wire_store, .off = wire_off,
	.start = wire_start, .darken = wire_darken,
};

/*
 * The machine's interrupt, whose line is on only while a frame is out.  A line
 * that stayed pending after its flag was cleared is no second end.
 */
static void
frame_ended(uint32_t machine)
{
	if ((pio0_hw->irq & 1u << machine) == 0)
		return;
	smlm_core_line_off(LINE(machine));
	pio0_hw->irq = 1u << machine;
	smlm_color_led_ended(sending[machine]);
}

void
smlm_color_led_ring(void)
{
	smlm_rp2_doorbell_ring();
}

void
smlm_rp2_generator_0(void)
{
	frame_ended(0);
}

void
smlm_rp2_generator_1(void)
{
	frame_ended(1);
}
