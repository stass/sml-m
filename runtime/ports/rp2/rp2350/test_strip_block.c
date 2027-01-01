/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's generators of a color LED's signal (color_led.c, compiled in here) under
 * the driver that programs use, over registers that are none: on a Cortex-M33 of
 * QEMU's, whose memory stands for them.  What the DMA channel is told to read is read
 * here at the frame's end, as late as the channel may.
 *
 * Each strip's place is as large as its entry states, between two guards.  A strip of
 * one pixel and strips far shorter than the entry admits change no word of a guard at
 * any step of their life, and the channel is led to no word outside the frame; and the
 * port reads quiet at no time from a frame's start to its end, by which an engine that
 * is given up holds its arena until the last frame is out.  While a frame is out the
 * line's pad is the state machine's and has its input on.  The state machine's program
 * and the signal are not in it.
 */

#include <stdint.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/pwm.h"
#include "hardware/structs/timer.h"
#include "hardware/sync.h"

#include "board.h"
#include "semihost.h"

static dma_hw_t		dma;
static pio_hw_t		pio;
static io_bank0_hw_t	io;
static pads_bank0_hw_t	pads;
static pwm_hw_t		pwm;
static timer_hw_t	timer;

static timer_hw_t	*timer_at_rest(void);

#undef dma_hw
#undef pio0_hw
#undef io_bank0_hw
#undef pads_bank0_hw
#undef pwm_hw
#undef timer0_hw
#define	dma_hw		(&dma)
#define	pio0_hw		(&pio)
#define	io_bank0_hw	(&io)
#define	pads_bank0_hw	(&pads)
#define	pwm_hw		(&pwm)
#define	timer0_hw	timer_at_rest()

/* The atomic views of a register lie elsewhere on the chip. */
#define	hw_set_bits(place, bits)	(*(place) |= (bits))
#define	hw_clear_bits(place, bits)	(*(place) &= ~(uint32_t)(bits))
#define	hw_xor_bits(place, bits)	(*(place) ^= (bits))

#include "color_led.c"
#include "clock.c"
#include "shared_alarm.c"

/* The timer, two of whose registers clear the bits that are written to them. */
static timer_hw_t *
timer_at_rest(void)
{
	timer.armed = 0;
	timer.intr = 0;
	return (&timer);
}

enum {
	LED_PAD = 18,
	STRIP_PAD = 5,
	GUARD = 0x5a5a5a5a,
	BEFORE = 4,			/* words */
	/* More than any fault here writes: the longest frame. */
	BEHIND = SMLM_RP2_STRIP_PIXELS + 4,
	WORDS = BEFORE + SMLM_RP2_STRIP_PIXELS + BEHIND,
	HOLD = SMLM_KINDS_END_ColorLed_strip_hold,
	OFF = SMLM_KINDS_END_ColorLed_strip_off,
};

SMLM_RP2_OWN_LED_GENERATOR;
SMLM_RP2_STRIP_GENERATOR;
enum { LED, SMLM_STRIP_UNIT_EDGE };
static const smlm_device_t table[] = {
	SMLM_RP2_OWN_LED_ENTRY(LED, "LED", LED_PAD)
	SMLM_RP2_STRIP_ENTRY(EDGE, "EDGE", STRIP_PAD)
};

alignas(8) static uint32_t memory[WORDS];

/* The strip under test. */
static const smlm_device_t *entry;
static uint32_t machine, pixels, place_words;
static void *const place = &memory[BEFORE];

extern uint32_t	smlm_qualify_stack_top[];
void		smlm_qualify_reset(void);

static void
must(bool holds, const char *what)
{
	if (holds)
		return;
	smlm_semihost_write(what);
	smlm_semihost_write("\n");
	smlm_semihost_finish(1);
}

void
smlm_rp2_force_reset(void)
{
	must(false, "a reset was forced");
	for (;;)
		;
}

void
smlm_rp2_doorbell_ring(void)
{
}

void
smlm_rp2_panel_stop(void)
{
}

bool
smlm_rp2_panel_rests(void)
{
	return (true);
}

static uint32_t
line_pad(void)
{
	return (machine == SMLM_RP2_LED_MACHINE ? LED_PAD : STRIP_PAD);
}

void
smlm_pin_release(uint32_t pin)
{
	must(pin == line_pad(), "another pad was let go");
}

static void
must_be_whole(void)
{
	for (uint32_t i = 0; i < WORDS; i++)
		if (i < BEFORE || i >= BEFORE + place_words)
			must(memory[i] == GUARD, "a word outside the place changed");
}

static bool
is_out(void)
{
	return ((dma.ch[machine].ctrl_trig & DMA_CH0_CTRL_TRIG_EN_BITS) != 0);
}

/*
 * Ends the frame that is out, whose pixels are all wire, and with it the last word
 * that the channel reads.
 */
static void
end_frame(uint32_t wire)
{
	const dma_channel_hw_t *const channel = &dma.ch[machine];
	const uint32_t *const words =
	    (const uint32_t *)(uintptr_t)channel->read_addr;
	/* Whole words, one after the other, at the machine's pace; no channel after. */
	const uint32_t control = DMA_CH0_CTRL_TRIG_EN_BITS |
	    DMA_CH0_CTRL_TRIG_INCR_READ_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    machine << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    (DREQ_PIO0_TX0 + machine) << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB;

	must(is_out() && !smlm_rp2_quiet(), "quiet while a frame is out");
	must(channel->transfer_count == 1 + pixels &&
	    words + channel->transfer_count == &memory[BEFORE + place_words] &&
	    words > &memory[BEFORE], "the channel reads another frame");
	must(channel->ctrl_trig == control && channel->write_addr ==
	    (uint32_t)(uintptr_t)&pio.txf[machine], "the channel does more");
	must(words[0] >> 16 == 24 * pixels - 1, "another count of bits");
	/* The machine drives the pad, whose input is on, so that its level can be read. */
	must(pads.io[line_pad()] == (SMLM_CHIP_PAD_REST | PADS_BANK0_GPIO0_IE_BITS) &&
	    io.io[line_pad()].ctrl == IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO0_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB, "the line's pad has its input off");
	for (uint32_t i = 1; i <= pixels; i++)
		must(words[i] == wire, "another color");
	dma.ch[machine].ctrl_trig = 0;
	pio.irq = 1u << machine;
	if (machine == 0)
		smlm_rp2_generator_0();
	else
		smlm_rp2_generator_1();
	must_be_whole();
}

static uint32_t
call(uint32_t operation, uint32_t first, uint32_t second)
{
	const uint32_t status = (uint32_t)smlm_color_led_calls[operation](place,
	    first, second, 0);

	must_be_whole();
	return (status);
}

/* What the load does, and the start of the apps. */
static void
configure(uint32_t end)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_grb,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = pixels,
	};

	place_words = (entry->storage.fixed + entry->storage.each *
	    (uint32_t)parameters[entry->storage.counted]) / sizeof(memory[0]);
	for (uint32_t i = 0; i < WORDS; i++)
		memory[i] = i < BEFORE || i >= BEFORE + place_words ? GUARD : 0;
	must(smlm_rp2_quiet(), "not quiet before the start");
	entry->configure(entry->state, entry->ready, place, parameters, NULL, end);
	must_be_whole();
}

static void
show_white(void)
{
	for (uint32_t i = 0; i < pixels; i++)
		must(call(SMLM_KINDS_OPERATION_ColorLed_strip_set, i,
		    0xffffff) == 0, "a set is refused");
	must(call(SMLM_KINDS_OPERATION_ColorLed_strip_set, pixels, 0xffffff) ==
	    SMLM_KINDS_ERROR_ColorLed_strip_set_Range, "a set past the strip");
	must(call(SMLM_KINDS_OPERATION_ColorLed_strip_show, 0, 0) == 0,
	    "a show is refused");
}

/*
 * A strip through an engine's life, which ends while a frame is out: the last frame
 * is the dark one of the reset under off, and that of the show under hold.
 */
static void
test_life(uint32_t device, uint32_t length, uint32_t end)
{
	entry = &table[device];
	machine = device == LED ? SMLM_RP2_LED_MACHINE : SMLM_RP2_STRIP_MACHINE;
	pixels = length;
	configure(end);
	end_frame(0);
	show_white();
	end_frame(0xffffff00);
	entry->reset(place, end);
	must_be_whole();
	if (end == OFF)
		end_frame(0);
	show_white();
	entry->reset(place, end);
	must_be_whole();
	smlm_rp2_quiesce();
	end_frame(0xffffff00);
	if (end == OFF)
		end_frame(0);
	must(!is_out() && smlm_rp2_quiet(), "not quiet behind the last frame");
	/* The arena is another's, and nothing leads to it. */
	for (uint32_t i = 0; i < WORDS; i++)
		memory[i] = GUARD;
	place_words = 0;
	smlm_rp2_quiesce();
	/* A line that stayed pending. */
	pio.irq = 0;
	smlm_rp2_generator_0();
	smlm_rp2_generator_1();
	must(smlm_rp2_quiet(), "not quiet with no strip");
	must_be_whole();
}

/*
 * The lines of the other drivers that write into an engine's arena, or read it, for as
 * long as they have their line on: the port's quiescing leaves each of them on, and the
 * port is quiet no sooner than it is off.
 */
static void
test_lines_that_stay(void)
{
	static const uint32_t lines[] = { I2C0_IRQ, I2C1_IRQ, UART0_IRQ, UART1_IRQ,
	    DMA_IRQ_1, SMLM_CHIP_RECORDER_LINE };

	for (uint32_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
		smlm_core_line_on(lines[i]);
		smlm_rp2_quiesce();
		must(!smlm_rp2_quiet(), "quiet while a driver has the arena");
		smlm_core_line_off(lines[i]);
		must(smlm_rp2_quiet(), "not quiet behind a driver's end");
	}
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	for (uint32_t end = HOLD; end <= OFF; end++) {
		test_life(LED, 1, end);
		test_life(SMLM_STRIP_UNIT_EDGE, 1, end);
		test_life(SMLM_STRIP_UNIT_EDGE, 30, end);
		test_life(SMLM_STRIP_UNIT_EDGE, SMLM_RP2_STRIP_PIXELS, end);
	}
	test_lines_that_stay();
	smlm_semihost_finish(0);
}

[[noreturn]] static void
faulted(void)
{
	smlm_semihost_finish(2);
}

[[gnu::section(".vectors"), gnu::used]]
static const smlm_core_vector_t vectors[] = {
	(smlm_core_vector_t)(uintptr_t)smlm_qualify_stack_top,
	smlm_qualify_reset, faulted, faulted, faulted, faulted, faulted, faulted
};
