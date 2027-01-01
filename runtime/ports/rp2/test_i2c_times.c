/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C bus's clock times and those about a start and a stop, read back on
 * the board from its two pads with nothing wired to them (port_test.h).  Two
 * parts always have an exchange waiting, so that each transfer follows the one
 * before as closely as it ever does.  A state machine of the second
 * programmable I/O block samples both pads at each cycle of the processor, and
 * a DMA channel keeps the samples.
 *
 * First nobody answers, and a transfer ends behind its address.  Then a second state
 * machine plays a part that acknowledges what it is sent: it counts the clock's falling
 * edges, and has a DMA channel pull the data line low, through the pad's control
 * register, for the ninth bit.  The driver knows of neither.
 *
 * A time runs from the sample that has the one edge to the sample that has the
 * other.  A line falls within nanoseconds, but rises by the pads' own pull-ups
 * alone, and is seen as high at the pad's threshold; how long that takes is
 * measured first.  The bus's specification has a line high at seven tenths of the
 * supply, which comes later, by up to the rise that it allows.  So a time that runs
 * from a rise has to be longer than the least by a whole such rise.  A time that
 * ends with a rise ends for the bus when the line leaves the low level, so the
 * rise that was measured is taken off it.
 *
 * All this comes behind an engine that had the controller on another pair of pads and is
 * gone.  Nothing of the bus appears there; and a part that acknowledges is heard, whose
 * every 0 the old pair, high where nothing is wired, would hide.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/resets.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/sio.h"

#include "i2c_pads.h"
#include "port_test.h"
#include "rp2.h"

/* The speed that both parts state, and so the bus's clock. */
#ifndef SMLM_TEST_I2C_HZ
#define	SMLM_TEST_I2C_HZ	SMLM_I2C_SLOW
#endif

#define	CASE	"board_i2c_times"

enum {
	DATA = 4,		/* the pad of the data line; the clock's is next */
	OLD_DATA = 8,		/* that of the engine before, of one controller */
	SAMPLES_IN_US = SYS_CLK_HZ / 1000000,
	WORDS = 8192,		/* a millisecond, two whole transfers and more */
	RISE_WORDS = 512,
	SAMPLES_IN_WORD = 16,
	CAPTURES = 64,
	SAMPLER = 0,		/* the state machines */
	PART = 1,
	SAMPLES = 2,		/* the DMA channels */
	PULLS = 3,
	WARM_US = 1000,		/* until both parts have an exchange waiting */
	SETTLED_US = 50,	/* a pad's rise, many times over */
	BOUND_US = 100000
};

/* The values of the data pad's control register: the controller's, and held low. */
enum {
	CONTROLLERS = IO_BANK0_GPIO3_CTRL_FUNCSEL_VALUE_I2C1_SCL <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB,
	HELD_LOW = CONTROLLERS |
	    IO_BANK0_GPIO0_CTRL_OEOVER_VALUE_ENABLE <<
	    IO_BANK0_GPIO0_CTRL_OEOVER_LSB |
	    IO_BANK0_GPIO0_CTRL_OUTOVER_VALUE_LOW <<
	    IO_BANK0_GPIO0_CTRL_OUTOVER_LSB
};
static_assert(CONTROLLERS == 3, "what the part's program makes of HELD_LOW");
static_assert(SMLM_RP2_I2C_OF(OLD_DATA) == SMLM_RP2_I2C_OF(DATA),
    "the two engines have one controller");

/*
 * The part, for an exchange of one byte each way: it acknowledges its address and
 * the byte written, then behind the repeated start its address again, and leaves
 * the line alone for the byte read, whose ninth bit is the controller's.  Behind a
 * start the clock falls once before the first bit.
 */
static const uint16_t part_program[] = {
	0x80a0,		/*  0: pull block; HELD_LOW, kept */
	0x20a1,		/*  1: wait 1 pin 1; the loop's start */
	0x2021,		/*  2: wait 0 pin 1; behind the start */
	0xe041,		/*  3: set y, 1 */
	0xe027,		/*  4: set x, 7; a byte to the part */
	0x20a1,		/*  5: wait 1 pin 1 */
	0x2021,		/*  6: wait 0 pin 1 */
	0x0045,		/*  7: jmp x--, 5 */
	0xa0c7,		/*  8: mov isr, osr */
	0x8020,		/*  9: push block; the data line low */
	0x20a1,		/* 10: wait 1 pin 1 */
	0x2021,		/* 11: wait 0 pin 1 */
	0x40e2,		/* 12: in osr, 2; the function's number alone */
	0x8020,		/* 13: push block; the data line let go of */
	0x0084,		/* 14: jmp y--, 4 */
	0x20a1,		/* 15: wait 1 pin 1 */
	0x2021,		/* 16: wait 0 pin 1; behind the repeated start */
	0xe027,		/* 17: set x, 7; the address again */
	0x20a1,		/* 18: wait 1 pin 1 */
	0x2021,		/* 19: wait 0 pin 1 */
	0x0052,		/* 20: jmp x--, 18 */
	0xa0c7,		/* 21: mov isr, osr */
	0x8020,		/* 22: push block */
	0x20a1,		/* 23: wait 1 pin 1 */
	0x2021,		/* 24: wait 0 pin 1 */
	0x40e2,		/* 25: in osr, 2 */
	0x8020,		/* 26: push block */
	0xe028,		/* 27: set x, 8; the byte read and its ninth bit */
	0x20a1,		/* 28: wait 1 pin 1 */
	0x2021,		/* 29: wait 0 pin 1 */
	0x005c,		/* 30: jmp x--, 28; the loop's end */
};
enum { PART_LOOP_START = 1, PART_LOOP_END = 30 };

/* The sampler: in pins, 2. */
enum { SAMPLER_AT = 31, SAMPLER_PROGRAM = 0x4002 };

static uint32_t samples[WORDS];

/*
 * The times that are measured, each with the bus's least in nanoseconds at 100 and
 * at 400 kHz, whether it runs from the rise of a line and whether it ends with one.
 */
typedef enum {
	STOP_TO_START, REPEATED_START, START_HOLD, STOP_SETUP, CLOCK_LOW,
	CLOCK_HIGH, CLOCK_PERIOD, TIMES
} bus_time_t;
static const struct {
	const char	*name;
	uint32_t	 least_100;
	uint32_t	 least_400;
	bool		 from_a_rise;
	bool		 to_a_rise;
} times[TIMES] = {
	[STOP_TO_START] = { "stop to start", 4700, 1300, true, false },
	[REPEATED_START] = { "clock high to repeated start", 4700, 600, true,
	    false },
	[START_HOLD] = { "start to clock low", 4000, 600, false, false },
	[STOP_SETUP] = { "clock high to stop", 4000, 600, true, true },
	[CLOCK_LOW] = { "clock low", 4700, 1300, false, true },
	[CLOCK_HIGH] = { "clock high", 4000, 600, true, false },
	[CLOCK_PERIOD] = { "clock period", 10000, 2500, false, false },
};

/* The longest rise that the bus's specification allows at each speed. */
enum { RISE_100_NS = 1000, RISE_400_NS = 300 };

/* The longer of the two lines' rises, in nanoseconds. */
static uint32_t risen_in;

/* What was seen of each, in samples. */
typedef struct {
	uint32_t	count[TIMES];
	uint32_t	least[TIMES];
	uint32_t	most[TIMES];
} seen_t;

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail(CASE, what, value));
}

static uint32_t
nanoseconds(uint32_t of_samples)
{
	return (of_samples * 1000 / SAMPLES_IN_US);
}

/* ---- the state machines ---- */

/* A state machine at its first instruction, stopped, and its queues empty. */
static void
machine_ready(uint32_t number, uint32_t first, uint32_t loop_start,
    uint32_t loop_end, uint32_t shift)
{
	pio_sm_hw_t *const sm = &pio1_hw->sm[number];

	hw_clear_bits(&pio1_hw->ctrl, 1u << number);
	sm->clkdiv = 1u << PIO_SM0_CLKDIV_INT_LSB;
	sm->execctrl = loop_end << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    loop_start << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	/* A change of the join empties both queues. */
	sm->shiftctrl = shift ^ PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS;
	sm->shiftctrl = shift;
	sm->pinctrl = DATA << PIO_SM0_PINCTRL_IN_BASE_LSB;
	hw_set_bits(&pio1_hw->ctrl, 1u << (PIO_CTRL_SM_RESTART_LSB + number));
	sm->instr = first;
}

static void
machine_start(uint32_t number)
{
	hw_set_bits(&pio1_hw->ctrl, 1u << number);
}

/* Words go from the queue of a state machine to a place, or to places in a row. */
static void
channel_start(uint32_t channel, uint32_t machine, volatile void *to,
    uint32_t words, bool in_a_row)
{
	dma_channel_hw_t *const c = &dma_hw->ch[channel];

	c->read_addr = (uint32_t)(uintptr_t)&pio1_hw->rxf[machine];
	c->write_addr = (uint32_t)(uintptr_t)to;
	c->transfer_count = words;
	c->ctrl_trig = (DREQ_PIO1_RX0 + machine) <<
	    DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    channel << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    (in_a_row ? DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS : 0) |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_EN_BITS;
}

static void
sampler_start(uint32_t words)
{
	/*
	 * The state machine ran on behind the last capture until its queue was
	 * full.  The queue is emptied before the channel can take those old words.
	 */
	machine_ready(SAMPLER, SAMPLER_AT, SAMPLER_AT, SAMPLER_AT,
	    PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS |
	    PIO_SM0_SHIFTCTRL_IN_SHIFTDIR_BITS |
	    PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS);
	channel_start(SAMPLES, SAMPLER, samples, words, true);
	machine_start(SAMPLER);
}

static bool
sampling(void)
{
	return ((dma_hw->ch[SAMPLES].ctrl_trig &
	    DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0);
}

/* On a bus with no transfer. */
static void
part_start(void)
{
	machine_ready(PART, 0, PART_LOOP_START, PART_LOOP_END, 0);
	channel_start(PULLS, PART, &io_bank0_hw->io[DATA].ctrl, UINT32_MAX,
	    false);
	pio1_hw->txf[PART] = HELD_LOW;
	machine_start(PART);
}

static void
part_stop(void)
{
	hw_clear_bits(&pio1_hw->ctrl, 1u << PART);
	dma_hw->abort = 1u << PULLS;
	while ((dma_hw->ch[PULLS].al1_ctrl & DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0)
		;
	io_bank0_hw->io[DATA].ctrl = CONTROLLERS;
}

static void
machines_begin(void)
{
	unreset_block_wait(RESETS_RESET_PIO1_BITS | RESETS_RESET_DMA_BITS);
	for (uint32_t i = 0; i < sizeof(part_program) / sizeof(part_program[0]);
	    i++)
		pio1_hw->instr_mem[i] = part_program[i];
	pio1_hw->instr_mem[SAMPLER_AT] = SAMPLER_PROGRAM;
}

/* ---- what the samples say ---- */

static uint32_t
sample(uint32_t at)
{
	return (samples[at / SAMPLES_IN_WORD] >> at % SAMPLES_IN_WORD * 2 & 3u);
}

static void
note(seen_t *seen, bus_time_t time, uint32_t taken)
{
	if (seen->count[time] == 0 || taken < seen->least[time])
		seen->least[time] = taken;
	if (seen->count[time] == 0 || taken > seen->most[time])
		seen->most[time] = taken;
	seen->count[time]++;
}

/*
 * The edges of a capture, which may begin within a transfer: a time is noted once
 * the edge that it runs from was seen.
 */
static void
look(seen_t *seen)
{
	enum { NOT_SEEN = UINT32_MAX };
	uint32_t before = sample(0);
	uint32_t rose = NOT_SEEN, fell = NOT_SEEN;	/* the clock */
	uint32_t started = NOT_SEEN, stopped = NOT_SEEN;

	for (uint32_t at = 1; at < WORDS * SAMPLES_IN_WORD; at++) {
		const uint32_t now = sample(at);
		const uint32_t changed = now ^ before;

		before = now;
		if (changed == 0)
			continue;
		if ((changed & I2C_CLOCK) != 0) {
			if ((now & I2C_CLOCK) != 0) {
				if (fell != NOT_SEEN)
					note(seen, CLOCK_LOW, at - fell);
				rose = at;
				continue;
			}
			if (started != NOT_SEEN)
				note(seen, START_HOLD, at - started);
			else if (rose != NOT_SEEN)
				note(seen, CLOCK_HIGH, at - rose);
			if (started == NOT_SEEN && fell != NOT_SEEN)
				note(seen, CLOCK_PERIOD, at - fell);
			started = NOT_SEEN;
			fell = at;
			continue;
		}
		if ((now & I2C_CLOCK) == 0)
			continue;
		if ((now & I2C_DATA) != 0) {
			if (rose != NOT_SEEN)
				note(seen, STOP_SETUP, at - rose);
			stopped = at;
			continue;
		}
		if (stopped != NOT_SEEN)
			note(seen, STOP_TO_START, at - stopped);
		else if (rose != NOT_SEEN)
			note(seen, REPEATED_START, at - rose);
		stopped = NOT_SEEN;
		started = at;
	}
}

/* ---- how long a line takes to rise ---- */

/*
 * The line of one pad is let go of by the same write that has the other's driven
 * low, so the samples have both: the samples from the one to the other.
 */
static bool
rise(uint32_t line, const char *what)
{
	const uint32_t both = I2C_BOTH << DATA;
	uint32_t from = 0, to;

	for (uint32_t pad = DATA; pad <= DATA + 1; pad++) {
		pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_IE_BITS |
		    PADS_BANK0_GPIO0_SCHMITT_BITS | PADS_BANK0_GPIO0_PUE_BITS |
		    PADS_BANK0_GPIO0_DRIVE_VALUE_4MA <<
		    PADS_BANK0_GPIO0_DRIVE_LSB;
		io_bank0_hw->io[pad].ctrl =
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0 <<
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	}
	sio_hw->gpio_clr = both;
	sio_hw->gpio_oe_clr = both;
	sio_hw->gpio_oe_set = line << DATA;
	for (uint64_t until = smlm_rp2_now_us() + SETTLED_US;
	    smlm_rp2_now_us() < until; )
		;
	sampler_start(RISE_WORDS);
	sio_hw->gpio_oe_togl = both;
	while (sampling())
		;
	sio_hw->gpio_oe_clr = both;
	while (from < RISE_WORDS * SAMPLES_IN_WORD &&
	    (sample(from) & ~line & I2C_BOTH) != 0)
		from++;
	to = from;
	while (to < RISE_WORDS * SAMPLES_IN_WORD && (sample(to) & line) == 0)
		to++;
	if (from == 0 || to == RISE_WORDS * SAMPLES_IN_WORD)
		return (fail(what, to));
	to = nanoseconds(to - from);
	smlm_port_test_value(CASE, what, to);
	if (to > risen_in)
		risen_in = to;
	return (true);
}

/* ---- the exchanges ---- */

enum { PARTS = 2 };

/* What an engine would reserve for each part: its client and its room. */
static struct {
	smlm_bus_client_t	client;
	uint8_t			room[SMLM_RP2_I2C_ROOM];
} parts[PARTS];

/* The outcomes that were not the wanted ones, and the last of them. */
static struct {
	uint32_t	count;
	uint32_t	last;
} others;

/* The levels that each line of the engine before was seen at, as bits of a set. */
static struct {
	uint32_t	high;
	uint32_t	low;
} old_pair;

static void
look_at_old_pair(void)
{
	const uint32_t lines = sio_hw->gpio_in >> OLD_DATA & I2C_BOTH;

	old_pair.high |= lines;
	old_pair.low |= ~lines & I2C_BOTH;
}

/*
 * Takes each outcome, and where more is wanted gives each part without an exchange
 * one of a byte each way.  Answers whether no part has an exchange.
 */
static bool
serve(uint32_t wanted, bool more)
{
	bool idle = true;

	look_at_old_pair();
	for (uint32_t i = 0; i < PARTS; i++) {
		smlm_bus_client_t *const part = &parts[i].client;
		smlm_lent_t lent;
		uint32_t answer;

		if (more && part->state == SMLM_BUS_IDLE &&
		    smlm_bus_lend_room(part, 1, &lent) == SMLM_BUS_LENT) {
			lent.room[0] = 0;
			smlm_bus_accept(part, 1, smlm_rp2_now_us());
		}
		answer = smlm_bus_lend_reply(part, &lent);
		if (answer == SMLM_BUS_LENT)
			smlm_bus_taken(part, lent.length);
		if (answer != SMLM_BUS_EMPTY && answer != wanted) {
			others.count++;
			others.last = answer;
		}
		if (part->state != SMLM_BUS_IDLE)
			idle = false;
	}
	return (idle);
}

/* The least and the most of each time in nanoseconds, and whether the least does. */
static bool
judge(const seen_t *seen, bool repeats)
{
	bool holds = true;

	for (uint32_t i = 0; i < TIMES; i++) {
		const uint32_t least = nanoseconds(seen->least[i]);
		uint32_t needed = SMLM_TEST_I2C_HZ <= SMLM_I2C_SLOW ?
		    times[i].least_100 : times[i].least_400;

		if (times[i].from_a_rise)
			needed += SMLM_TEST_I2C_HZ <= SMLM_I2C_SLOW ? RISE_100_NS :
			    RISE_400_NS;
		if (times[i].to_a_rise)
			needed += risen_in;

		if (seen->count[i] == 0) {
			if (i == REPEATED_START && !repeats)
				continue;
			holds = smlm_port_test_fail(times[i].name,
			    "seen", 0);
			continue;
		}
		smlm_port_test_value(times[i].name, "seen", seen->count[i]);
		smlm_port_test_value(times[i].name, "most",
		    nanoseconds(seen->most[i]));
		smlm_port_test_value(times[i].name, "least", least);
		/* A clock of another speed than the parts state is too slow. */
		if (i == CLOCK_PERIOD && least >= 2 * needed)
			holds = smlm_port_test_fail(times[i].name,
			    "too long, wanted", needed);
		if (least < needed)
			holds = smlm_port_test_fail(times[i].name,
			    "too short, needed", needed);
	}
	return (holds);
}

static bool
measure(uint32_t outcome, bool repeats)
{
	seen_t seen = { 0 };
	uint64_t until;
	bool ok;

	others.count = 0;
	for (uint32_t i = 0; i < CAPTURES; i++) {
		until = smlm_rp2_now_us() + WARM_US;
		while (smlm_rp2_now_us() < until)
			(void)serve(outcome, true);
		sampler_start(WORDS);
		while (sampling())
			(void)serve(outcome, true);
		smlm_port_test_pass();
		look(&seen);
	}
	until = smlm_rp2_now_us() + BOUND_US;
	while (!serve(outcome, false))
		if (smlm_rp2_now_us() > until)
			return (fail("an exchange without an end", 0));
	ok = judge(&seen, repeats);
	if ((old_pair.high & old_pair.low) != 0)
		ok = fail("the bus is on the pads of the engine before, lines",
		    old_pair.high & old_pair.low);
	if (others.count != 0) {
		smlm_port_test_value(CASE, "other outcomes", others.count);
		ok = fail("the last of them", others.last);
	}
	return (ok);
}

static bool
nobody(void)
{
	smlm_port_test_value(CASE, "nobody answers, hertz", SMLM_TEST_I2C_HZ);
	return (measure(SMLM_I2C_NO_ANSWER, false));
}

static bool
somebody(void)
{
	bool ok;

	smlm_port_test_value(CASE, "every byte answered, hertz",
	    SMLM_TEST_I2C_HZ);
	part_start();
	ok = measure(SMLM_BUS_LENT, true);
	part_stop();
	return (ok);
}

/* No device interrupts here. */
void
smlm_port_test_device_irq(void)
{
}

bool
smlm_port_test_run(void)
{
	static const int64_t values[PARTS][SMLM_KINDS_PARAMETERS_I2c_device] = {
		{ 0x2a, SMLM_TEST_I2C_HZ }, { 0x55, SMLM_TEST_I2C_HZ } };
	static const int64_t slow[] = { 0x2a, SMLM_I2C_SLOW };
	static smlm_rp2_i2c_pair_t pair = { DATA }, old = { OLD_DATA };
	bool ok;

	machines_begin();
	ok = rise(I2C_DATA, "the data line rises in");
	ok = rise(I2C_CLOCK, "the clock line rises in") && ok;
	/* An engine before this one had a slow part, on other pads; both are forgotten. */
	smlm_rp2_i2c_configure(&old, &smlm_rp2_i2c_ready[0], &parts[0], slow,
	    NULL, 0);
	smlm_port_test_quiesce();
	memset(parts, 0, sizeof(parts));
	for (uint32_t i = 0; i < PARTS; i++)
		smlm_rp2_i2c_configure(&pair, &smlm_rp2_i2c_ready[i],
		    &parts[i], values[i], NULL, 0);
	/* Each measured, whatever the one before says. */
	ok = nobody() && ok;
	ok = somebody() && ok;
	return (smlm_port_test_report(CASE, ok));
}
