/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus on a Pico (port_test.h), with parts whose selects are GP17 and GP20: the
 * pads as a state machine samples them, the times of whole rooms, and rooms at the
 * fastest clock while every other channel of the DMA that a firmware may have works
 * without a pause.
 *
 * The driver sends zeros while a reply comes in.  With nothing wired the in pad's pull-up
 * makes the reply all ones, and with the pad pulled down it is all zeros.  With
 * SMLM_RP2_SPI_WIRE it is zeros over a wire from the out pad, GP19, to the in pad, GP16.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/resets.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/dma_debug.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/spi.h"
#include "hardware/structs/timer.h"

#include "port_test.h"
#include "rp2.h"
#include "smlm_kinds.h"
#include "spi_pads.h"
#include "state_machine.h"

#define	CASE	"board_spi_bus"

enum {
	ROOM = SMLM_RP2_SPI_ROOM,
	PARTS = 2,
	SAMPLER = 0,		/* the state machine */
	SAMPLES = 7,		/* the DMA channel behind the bus's */
	OTHERS = 5,		/* the channels before the bus's */
	WORDS = 1024,
	ROOMS = 1000,
	/* Behind the second at which a turn is too old. */
	BOUND_US = 3000000,
	LEFT = 0xa5,
#ifndef SMLM_RP2_SPI_WIRE
	IN_LEVEL = 0xff
#else
	IN_LEVEL = 0
#endif
};

/* The pads that are sampled, from the in pad on, as the bits of a sample. */
enum { FIRST_PAD = 16, CLOCK = 1 << 2, OUT = 1 << 3 };
static const uint8_t selects[PARTS] = { 1 << 1, 1 << 4 };
static const char *const names[PARTS] = { "GP17", "GP20" };

extern const smlm_board_t smlm_board;

static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t bytes[sizeof(smlm_spi_part_t) + ROOM];
} places[PARTS];
static const smlm_device_t *bus;
static uint32_t samples[WORDS];

static uint8_t *
room_of(uint32_t part)
{
	return (places[part].bytes + sizeof(smlm_spi_part_t));
}

/* The entry of this kind and name, by its place in the board's table. */
static uint32_t
entry(uint32_t kind, const char *name)
{
	uint32_t i = 0;

	while (i < smlm_board.device_count &&
	    (smlm_board.devices[i].kind != &smlm_kinds_table[kind] ||
	    __builtin_strcmp(smlm_board.devices[i].name, name) != 0))
		i++;
	return (i);
}

static bool
falls_quiet(uint32_t within_us)
{
	const uint64_t until = smlm_rp2_now_us() + within_us;

	while (!smlm_rp2_quiet()) {
		smlm_rp2_feed();
		if (smlm_rp2_now_us() > until)
			return (false);
	}
	return (true);
}

/* Both parts for a new engine, at this clock and in a mode each. */
static bool
configure(uint32_t rate, uint32_t first_mode, uint32_t second_mode)
{
	const uint32_t modes[PARTS] = { first_mode, second_mode };

	smlm_port_test_quiesce();
	if (!falls_quiet(BOUND_US))
		return (smlm_port_test_fail(CASE, "not quiet before", rate));
	__builtin_memset(places, 0, sizeof(places));
	for (uint32_t i = 0; i < PARTS; i++) {
		const int64_t values[SMLM_KINDS_PARAMETERS_Spi_device] = {
			[SMLM_KINDS_PARAMETER_Spi_device_mode] = modes[i],
			[SMLM_KINDS_PARAMETER_Spi_device_rate] = rate,
			[SMLM_KINDS_PARAMETER_Spi_device_select] =
			    entry(SMLM_KINDS_KIND_Pin_output, names[i]),
		};

		bus->ready[i].signaled = 0;
		smlm_spi_configure(bus->state, &bus->ready[i], &places[i], values, NULL,
		    SMLM_KINDS_END_Spi_device_finish);
	}
	return (true);
}

/*
 * An exchange of the part: count bytes, each from its place, and wanted back.  It and
 * the next stand by themselves, since the stack's bound knows by their names what they
 * call.
 */
[[gnu::noinline]] static bool
spi_test_begin(uint32_t part, uint32_t count, uint32_t wanted)
{
	const smlm_scope_t *const scope =
	    &smlm_spi_scopes[SMLM_KINDS_OPERATION_Spi_device_exchange];
	smlm_lent_t lent = { 0 };

	if (scope->open(&places[part], wanted, 0, 0, &lent) != 0)
		return (smlm_port_test_fail(CASE, "an exchange is refused", part));
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)(LEFT + part + 29 * i);
	scope->close(&places[part], count);
	return (true);
}

[[gnu::noinline]] static bool
spi_test_take(uint32_t part)
{
	const smlm_scope_t *const scope =
	    &smlm_spi_scopes[SMLM_KINDS_OPERATION_Spi_device_answer];
	smlm_lent_t lent = { 0 };

	if (scope->open(&places[part], 0, 0, 0, &lent) != 0)
		return (smlm_port_test_fail(CASE, "no outcome", part));
	scope->close(&places[part], 0);
	return (true);
}

/* Waits for the part's report, and takes its outcome. */
static bool
finish(uint32_t part)
{
	volatile typeof(bus->ready->signaled) *const signaled = &bus->ready[part].signaled;
	const uint64_t until = smlm_rp2_now_us() + BOUND_US;

	while (*signaled == 0) {
		smlm_rp2_feed();
		if (smlm_rp2_now_us() > until)
			return (smlm_port_test_fail(CASE, "never reported", part));
	}
	*signaled = 0;
	return (spi_test_take(part));
}

/* Whether the whole room is of this level. */
static bool
room_is(uint32_t part, uint8_t level)
{
	for (uint32_t i = 0; i < ROOM; i++)
		if (room_of(part)[i] != level)
			return (smlm_port_test_fail(CASE, "another byte came in",
			    i << 8 | room_of(part)[i]));
	return (true);
}

/* ------------------------------------------------------------------- the sampler */

/* Samples the eight pads from the in pad on, one in so many cycles of the processor. */
static void
sample(uint32_t cycles)
{
	pio_sm_hw_t *const sm = &pio1_hw->sm[SAMPLER];
	dma_channel_hw_t *const channel = &dma_hw->ch[SAMPLES];

	unreset_block_wait(RESETS_RESET_PIO1_BITS);
	hw_clear_bits(&pio1_hw->ctrl, 1u << SAMPLER);
	pio1_hw->instr_mem[0] = IN(PINS, 8);
	sm->clkdiv = cycles << PIO_SM0_CLKDIV_INT_LSB;
	sm->execctrl = 0;
	/* Both joins off empty the queue; the first sample ends lowest. */
	sm->shiftctrl = 0;
	sm->shiftctrl = PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS |
	    PIO_SM0_SHIFTCTRL_IN_SHIFTDIR_BITS | PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS;
	sm->pinctrl = FIRST_PAD << PIO_SM0_PINCTRL_IN_BASE_LSB;
	hw_set_bits(&pio1_hw->ctrl, 1u << (PIO_CTRL_SM_RESTART_LSB + SAMPLER));
	sm->instr = JUMP(0);
	/* Any write: the channel counts what the queue asks for from here on. */
	dma_debug_hw->ch[SAMPLES].dbg_ctdreq = 0;
	channel->read_addr = (uint32_t)(uintptr_t)&pio1_hw->rxf[SAMPLER];
	channel->write_addr = (uint32_t)(uintptr_t)samples;
	channel->transfer_count = WORDS;
	channel->ctrl_trig = DREQ_PIO1_RX0 << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    SAMPLES << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_EN_BITS;
	hw_set_bits(&pio1_hw->ctrl, 1u << SAMPLER);
}

static void
wait_for_samples(void)
{
	while ((dma_hw->ch[SAMPLES].ctrl_trig & DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0)
		smlm_rp2_feed();
	hw_clear_bits(&pio1_hw->ctrl, 1u << SAMPLER);
}

/* A transaction as the pads show it, its times in samples. */
typedef struct {
	uint32_t	fell, rose;
	uint32_t	first, last;	/* edges of the clock */
	uint32_t	one, eight;	/* where these bits of the first byte are taken */
	uint32_t	bits;
	uint32_t	sent;		/* the last 32 of them */
} seen_t;

/* Finds the transaction of the part from a sample on. */
static bool
find(uint32_t part, uint32_t from, uint32_t mode, seen_t *seen)
{
	const uint8_t *const at = (const uint8_t *)samples;
	const uint32_t count = sizeof(samples);
	const uint8_t select = selects[part], other = selects[1 - part];
	/* The level of the clock behind an edge at which a bit is taken. */
	const bool taken_high = mode == 0 || mode == 3;
	/* Where the mode has the clock rest, as each edge of the select finds it. */
	const uint8_t rests = mode >= 2 ? CLOCK : 0;
	uint32_t i = from + 1;

	*seen = (seen_t){ 0 };
	while (i < count && (at[i] & select) != 0)
		i++;
	seen->fell = i;
	for (; i < count && (at[i] & select) == 0; i++) {
		if ((at[i] & other) == 0)
			return (smlm_port_test_fail(CASE, "two selects low", i));
		if (((at[i] ^ at[i - 1]) & CLOCK) == 0 || i == seen->fell)
			continue;
		if (seen->first == 0)
			seen->first = i;
		seen->last = i;
		if (((at[i] & CLOCK) != 0) == taken_high) {
			seen->bits++;
			if (seen->bits == 1)
				seen->one = i;
			if (seen->bits == 8)
				seen->eight = i;
			seen->sent = seen->sent << 1 | ((at[i] & OUT) != 0 ? 1 : 0);
		}
	}
	seen->rose = i;
	if (i == count)
		return (smlm_port_test_fail(CASE, "no whole transaction", part));
	if ((at[seen->fell] & CLOCK) != rests || (at[i] & CLOCK) != rests)
		return (smlm_port_test_fail(CASE, "the clock rests otherwise", mode));
	return (true);
}

/*
 * The times of a select, each a microsecond at the least, the bytes that went out, and the
 * clock's period, in cycles of the processor, of which a sample takes so many.
 */
static bool
test_selects(uint32_t rate, uint32_t period, uint32_t cycles, uint32_t first_mode,
    uint32_t second_mode)
{
	enum { SEND = 2, WANT = 1 };
	const uint32_t modes[PARTS] = { first_mode, second_mode };
	/* A sample less, since a level may change just behind one. */
	const uint32_t least = SYS_CLK_HZ / 1000000 / cycles - 1;
	seen_t seen[PARTS];
	uint32_t took;

	if (!configure(rate, first_mode, second_mode))
		return (false);
	sample(cycles);
	for (uint32_t i = 0; i < PARTS; i++)
		if (!spi_test_begin(i, SEND, WANT))
			return (false);
	wait_for_samples();
	for (uint32_t i = 0; i < PARTS; i++) {
		const uint32_t sent = (uint32_t)(uint8_t)(LEFT + i) << 16 |
		    (uint32_t)(uint8_t)(LEFT + i + 29) << 8;

		if (!finish(i) || !find(i, i == 0 ? 0 : seen[0].rose, modes[i], &seen[i]))
			return (false);
		if (seen[i].bits != 8 * (SEND + WANT) || seen[i].sent != sent)
			return (smlm_port_test_fail(CASE, "other bits went out",
			    seen[i].sent));
		took = (seen[i].eight - seen[i].one) * cycles;
		if (took + cycles < 7 * period || took > 7 * period + cycles)
			return (smlm_port_test_fail(CASE, "another clock, cycles", took));
		if (seen[i].first - seen[i].fell < least)
			return (smlm_port_test_fail(CASE, "clocked soon",
			    seen[i].first - seen[i].fell));
		if (seen[i].rose - seen[i].last < least)
			return (smlm_port_test_fail(CASE, "rises soon",
			    seen[i].rose - seen[i].last));
		smlm_port_test_value(CASE, "ns from a select to the clock",
		    (seen[i].first - seen[i].fell) * cycles * 8);
		smlm_port_test_value(CASE, "ns from the clock to a select",
		    (seen[i].rose - seen[i].last) * cycles * 8);
	}
	if (seen[1].fell - seen[0].rose < least)
		return (smlm_port_test_fail(CASE, "falls soon",
		    seen[1].fell - seen[0].rose));
	smlm_port_test_value(CASE, "ns between two selects",
	    (seen[1].fell - seen[0].rose) * cycles * 8);
	return (true);
}
static_assert(SYS_CLK_HZ == 125000000, "a cycle of 8 ns");

/* -------------------------------------------------------------------- the times */

/* A room each way at the slowest clock: eight periods for a byte, or ten with the pause. */
static bool
test_longest(uint32_t mode)
{
	const uint32_t period_us = 1000000 / SMLM_RP2_SPI_SLOWEST;
	const uint32_t least = 2 * ROOM * 8 * period_us;
	uint64_t began;
	uint32_t us;

	if (!configure(SMLM_RP2_SPI_SLOWEST, mode, mode))
		return (false);
	began = smlm_rp2_now_us();
	if (!spi_test_begin(0, ROOM, ROOM) || !finish(0))
		return (false);
	us = (uint32_t)(smlm_rp2_now_us() - began);
	smlm_port_test_value(CASE, "mode", mode);
	smlm_port_test_value(CASE, "us of a room each way at 100 kHz", us);
	/* The handler's two waits are allowed a millisecond each. */
	if (us < least || us > least / 8 * 10 + 2000)
		return (smlm_port_test_fail(CASE, "another time of a room", us));
	return (room_is(0, IN_LEVEL));
}

/* -------------------------------------------------------------------- the traffic */

static volatile uint32_t nowhere;

/* The other channels copy the timer's count, a slow read each, without a pause. */
static void
others_work(bool work)
{
	const uint32_t all = (1u << OTHERS) - 1;

	if (!work) {
		for (uint32_t i = 0; i < OTHERS; i++)
			hw_clear_bits(&dma_hw->ch[i].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
		dma_hw->abort = all;
		while ((dma_hw->abort & all) != 0)
			;
		return;
	}
	for (uint32_t i = 0; i < OTHERS; i++) {
		dma_channel_hw_t *const channel = &dma_hw->ch[i];

		channel->read_addr = (uint32_t)(uintptr_t)&timer_hw->timerawl;
		channel->write_addr = (uint32_t)(uintptr_t)&nowhere;
		channel->transfer_count = UINT32_MAX;
		channel->ctrl_trig = DREQ_FORCE << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
		    i << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
		    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
		    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
		    DMA_CH0_CTRL_TRIG_EN_BITS;
	}
}

/* The in pad, with nothing on it, is pulled down until the next configuration. */
static void
in_is_low(void)
{
	hw_write_masked(&pads_bank0_hw->io[FIRST_PAD], PADS_BANK0_GPIO16_PDE_BITS,
	    PADS_BANK0_GPIO16_PUE_BITS | PADS_BANK0_GPIO16_PDE_BITS);
}

/* Whole rooms at the fastest clock, of which each byte comes in: a lost one is no end. */
static bool
test_traffic(uint32_t mode, bool low, bool others)
{
	const uint8_t level = low ? 0 : IN_LEVEL;
	bool good = configure(SMLM_RP2_SPI_FASTEST, mode, mode);
	uint64_t began;

	/* The controller leaves its reset with the first exchange. */
	good = good && spi_test_begin(0, 1, 0) && finish(0);
	if (low)
		in_is_low();
	if (others)
		others_work(true);
	began = smlm_rp2_now_us();
	for (uint32_t i = 0; good && i < ROOMS; i++) {
		const uint32_t part = i % PARTS;

		good = spi_test_begin(part, ROOM, ROOM) && finish(part) &&
		    room_is(part, level);
	}
	if (others)
		others_work(false);
	if (good)
		smlm_port_test_value(CASE, others ?
		    "us of a thousand rooms each way, the DMA busy" :
		    "us of a thousand rooms each way",
		    (uint32_t)(smlm_rp2_now_us() - began));
	return (good);
}

/* ------------------------------------------------------------------- what is left */

/* An exchange of nothing is reported and moves no select. */
static bool
test_nothing(void)
{
	if (!configure(1000000, 0, 0) || !spi_test_begin(0, 0, 0) || !finish(0))
		return (false);
	return (true);
}

/* An exchange goes on behind the port's quiescing, and then nothing writes a place. */
static bool
test_given_up(void)
{
	const uint32_t both = 1u << 17 | 1u << 20;

	if (!configure(SMLM_RP2_SPI_SLOWEST, 0, 3) || !spi_test_begin(0, ROOM, ROOM))
		return (false);
	smlm_port_test_quiesce();
	if (smlm_rp2_quiet())
		return (smlm_port_test_fail(CASE, "quiet with an exchange", 0));
	if (!falls_quiet(60000))
		return (smlm_port_test_fail(CASE, "never quiet", 0));
	if ((sio_hw->gpio_in & both) != both)
		return (smlm_port_test_fail(CASE, "quiet with a select low",
		    sio_hw->gpio_in));
	__builtin_memset(places, LEFT, sizeof(places));
	for (const uint64_t until = smlm_rp2_now_us() + 10000; smlm_rp2_now_us() < until; )
		smlm_rp2_feed();
	return (room_is(0, LEFT));
}

bool
smlm_port_test_run(void)
{
	const uint32_t at = entry(SMLM_KINDS_KIND_Spi_device, "SPI");
	bool good;

	if (at == smlm_board.device_count)
		return (smlm_port_test_fail(CASE, "no entry", 0));
	bus = &smlm_board.devices[at];
	smlm_rp2_run_out("the bus begins");
	good = test_nothing() && test_selects(1000000, 126, 8, 0, 3) &&
	    test_selects(1000000, 126, 8, 1, 2) &&
	    test_selects(SMLM_RP2_SPI_FASTEST, 8, 2, 3, 0) &&
	    test_selects(SMLM_RP2_SPI_FASTEST, 8, 2, 2, 1) && test_given_up();
	for (uint32_t mode = 0; good && mode < 4; mode++)
		good = test_longest(mode) && test_traffic(mode, false, false) &&
		    test_traffic(mode, false, true);
#ifndef SMLM_RP2_SPI_WIRE
	good = good && test_traffic(0, true, true) && test_traffic(3, true, true);
#endif
	smlm_port_test_quiesce();
	return (smlm_port_test_report(CASE, good));
}

void
smlm_port_test_device_irq(void)
{
}
