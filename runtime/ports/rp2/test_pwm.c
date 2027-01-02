/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The PWM outputs on the board, with nothing wired to it: a state machine of the
 * programmable I/O block reads the pad's input and hands over the length of
 * each high and each low time, one after the other, and a DMA channel stores
 * them.  So every pulse of a wave is seen, while the driver works.  The test turns
 * a pad's input on where it reads the pad, since a pad at rest has it off on the
 * RP2350.  What an end leaves on a pad, the converter reads, which needs no input.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hardware/regs/dreq.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/adc.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/pwm.h"
#include "hardware/structs/resets.h"

#include "analog.h"
#include "board.h"
#include "chip_registers.h"
#include "core.h"
#include "cycle_count.h"
#include "pin_level.h"
#include "port_test.h"
#include "pwm_wave.h"
#include "rp2.h"
#include "timer.h"

#define	CASE	"board_pwm"

/*
 * The state machine's program.  It waits for a rising edge; then X counts down
 * once for each two cycles that the pad is high, its complement is handed over,
 * and the same for each two cycles that it is low, for ever.
 */
static const uint16_t sampler[] = {
	0x2020,		/*  0: wait 0 pin 0 */
	0x20a0,		/*  1: wait 1 pin 0 */
	0xa02b,		/*  2: mov x, ~null; the loop's start */
	0x0044,		/*  3: jmp x--, 4 */
	0x00c3,		/*  4: jmp pin, 3 */
	0xa0c9,		/*  5: mov isr, ~x */
	0x8000,		/*  6: push noblock */
	0xa02b,		/*  7: mov x, ~null */
	0x00ca,		/*  8: jmp pin, 10 */
	0x0048,		/*  9: jmp x--, 8 */
	0xa0c9,		/* 10: mov isr, ~x */
	0x8000,		/* 11: push noblock; the loop's end */
};
enum { LOOP_START = 2, LOOP_END = 11 };

/* The cycles of a time beside the two of each count. */
enum { HIGH_CYCLES = 3, LOW_CYCLES = 4 };

/* What two readings of an edge, two cycles apart each, can be off by. */
enum { SAMPLE_CYCLES = 3 };

enum { CHANNEL = 11, TIMES = 512 };
static uint32_t times[TIMES];

/* The most cycles that a load takes, from the wrap to the new wave's first count. */
enum { LOAD_CYCLES = 200 };

/* The pad that most cases use, and its entry. */
enum { PAD = 5 };
static uint32_t entry;

/* A pad that is an input of the converter too, and nobody's on the boards. */
enum { ANALOG_INPUT = 1, ANALOG_PAD = SMLM_CHIP_FIRST_ANALOG + ANALOG_INPUT };

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail(CASE, what, value));
}

static uint32_t
seen(void)
{
	return (TIMES - dma_hw->ch[CHANNEL].transfer_count);
}

/* The pad's input on, until the pad is released. */
static void
listen(uint32_t pad)
{
	hw_set_bits(&pads_bank0_hw->io[pad], PADS_BANK0_GPIO0_IE_BITS);
}

static bool
pad_is_high(uint32_t pad)
{
	return ((sio_hw->gpio_in >> pad & 1u) != 0);
}

/* How many times were seen; an abort leaves the channel's count at 0. */
static uint32_t
sampler_stop(void)
{
	uint32_t count;

	pio0_hw->ctrl = 0;
	count = seen();
	/* An abort may start a channel of the RP2350 again that is still on. */
	hw_clear_bits(&dma_hw->ch[CHANNEL].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
	dma_hw->abort = 1u << CHANNEL;
	while (dma_hw->ch[CHANNEL].al1_ctrl & DMA_CH0_CTRL_TRIG_BUSY_BITS)
		continue;
	__asm__ volatile ("" : : : "memory");
	return (count);
}

/* From the pad's next rising edge on. */
static void
sampler_start(uint32_t pad)
{
	const uint32_t blocks = RESETS_RESET_PIO0_BITS | RESETS_RESET_DMA_BITS;
	pio_sm_hw_t *const machine = &pio0_hw->sm[0];

	listen(pad);
	hw_clear_bits(&resets_hw->reset, blocks);
	while ((resets_hw->reset_done & blocks) != blocks)
		continue;
	(void)sampler_stop();
	for (uint32_t i = 0; i < sizeof(sampler) / sizeof(sampler[0]); i++)
		pio0_hw->instr_mem[i] = sampler[i];
	machine->clkdiv = 1u << PIO_SM0_CLKDIV_INT_LSB;
	machine->execctrl = pad << PIO_SM0_EXECCTRL_JMP_PIN_LSB |
	    LOOP_END << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    LOOP_START << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	machine->pinctrl = pad << PIO_SM0_PINCTRL_IN_BASE_LSB;
	/* The queue joined is emptied by the change. */
	machine->shiftctrl = 0;
	machine->shiftctrl = PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS;
	pio0_hw->ctrl = 1u << PIO_CTRL_SM_RESTART_LSB;
	machine->instr = 0;
	dma_hw->ch[CHANNEL].read_addr = (uintptr_t)&pio0_hw->rxf[0];
	dma_hw->ch[CHANNEL].write_addr = (uintptr_t)times;
	dma_hw->ch[CHANNEL].transfer_count = TIMES;
	dma_hw->ch[CHANNEL].ctrl_trig = DMA_CH0_CTRL_TRIG_EN_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
	    CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DREQ_PIO0_RX0 << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB;
	pio0_hw->ctrl = 1u << PIO_CTRL_SM_ENABLE_LSB;
}

/* Until so many times were seen, or false after wait_us with none more. */
static bool
see(uint32_t count, uint32_t wait_us)
{
	const uint64_t until = smlm_rp2_now_us() + wait_us;

	while (seen() < count) {
		smlm_port_test_pass();
		if (smlm_rp2_now_us() > until)
			return (false);
	}
	return (true);
}

static uint32_t
high_cycles(uint32_t pulse)
{
	return (2 * times[2 * pulse] + HIGH_CYCLES);
}

static uint32_t
low_cycles(uint32_t pulse)
{
	return (2 * times[2 * pulse + 1] + LOW_CYCLES);
}

/* A time in whole cycles, and cycles in whole nanoseconds. */
static uint32_t
cycles_in(uint32_t ns)
{
	return (ns * SMLM_RP2_WAVE_SPAN_CYCLES / SMLM_RP2_WAVE_SPAN_NS);
}

static uint32_t
ns_in(uint32_t cycles)
{
	return (cycles * SMLM_RP2_WAVE_SPAN_NS / SMLM_RP2_WAVE_SPAN_CYCLES);
}

/* The cycles of a count of the wave of period_ns. */
static uint32_t
count_cycles(uint32_t period_ns)
{
	const uint32_t longest = SMLM_RP2_WAVE_SPAN_NS * SMLM_RP2_WAVE_COUNTS;

	return ((period_ns * SMLM_RP2_WAVE_SPAN_CYCLES + longest - 1) / longest);
}

/* The cycles of the period that the slice makes of period_ns: whole counts. */
static uint32_t
period_cycles(uint32_t period_ns)
{
	const uint32_t count = count_cycles(period_ns);

	return ((cycles_in(period_ns) + count / 2) / count * count);
}

/* Whether so many cycles are ns rounded to a count of the wave of period_ns. */
static bool
close_to(uint32_t cycles, uint32_t ns, uint32_t period_ns)
{
	const uint32_t want = cycles_in(ns);
	const uint32_t slack = count_cycles(period_ns) / 2 + SAMPLE_CYCLES;

	return (cycles + slack >= want && cycles <= want + slack);
}

/* What each entry of the board's table keeps while it is an output. */
enum { ENTRIES = 256 };
static smlm_rp2_output_t places[ENTRIES];

/* Out of line, so that one function makes the call through the table. */
[[gnu::noinline]] static uint64_t
set_wave(uint32_t of, int32_t period, int32_t high)
{
	return (smlm_pwm_calls[SMLM_KINDS_OPERATION_Pwm_output_set](
	    &places[of], (uint32_t)period, (uint32_t)high, 0));
}

static bool
set(uint32_t of, int32_t period, int32_t high)
{
	return ((uint32_t)set_wave(of, period, high) == 0);
}

/* The end policy of the output that was begun last. */
static uint32_t ending;

/* As a new engine does, behind the port's quiesce, which lets no load come. */
static void
begin(uint32_t of, uint32_t end)
{
	ending = end;
	hw_clear_bits(&pwm_hw->inte, 1u << SMLM_CHIP_PWM_COUNTER_OF(
	    smlm_number_of(smlm_board.devices[of].state)));
	places[of] = (smlm_rp2_output_t){ 0 };
	smlm_pwm_configure(smlm_board.devices[of].state, NULL, &places[of], NULL,
	    NULL, end);
}

static void
finish(uint32_t of)
{
	smlm_pwm_reset(&places[of], ending);
}

static bool
driven(uint32_t pad)
{
	return ((io_bank0_hw->io[pad].status &
	    IO_BANK0_GPIO0_STATUS_OETOPAD_BITS) != 0);
}

/* The pad keeps the level for so long, looked at some millions of times a second. */
static bool
steady(uint32_t pad, bool high, uint32_t us)
{
	uint64_t until;

	listen(pad);
	/* The input's first look at the pad is some cycles old. */
	(void)smlm_rp2_pin_levels();
	until = smlm_rp2_now_us() + us;
	while (smlm_rp2_now_us() < until)
		if (pad_is_high(pad) != high)
			return (false);
	return (driven(pad));
}

/* Lets what was set last take effect: twice the longest period in use. */
static void
settle(uint32_t us)
{
	const uint64_t until = smlm_rp2_now_us() + us;

	while (smlm_rp2_now_us() < until)
		smlm_port_test_pass();
}

/* The next three pulses that the sampler sees are this wave's. */
static bool
next_pulses(uint32_t period, uint32_t high)
{
	uint32_t count;
	bool ok;

	ok = see(6, period / 1000 * 6 + 1000);
	count = sampler_stop();
	for (uint32_t i = 0; ok && i < 3; i++)
		ok = close_to(high_cycles(i), high, period) &&
		    close_to(high_cycles(i) + low_cycles(i), period, period);
	if (!ok) {
		(void)fail("asked, period", period);
		(void)fail("asked, high", high);
		(void)fail("times seen", count);
		(void)fail("cycles high", high_cycles(0));
		(void)fail("cycles low", low_cycles(0));
	}
	return (ok);
}

/* The wave on the pad is this one. */
static bool
makes(uint32_t pad, uint32_t period, uint32_t high)
{
	sampler_start(pad);
	return (next_pulses(period, high));
}

static bool
is_output(uint32_t of)
{
	return (smlm_board.devices[of].kind ==
	    &smlm_kinds_table[SMLM_KINDS_KIND_Pwm_output]);
}

static uint32_t
pad_of(uint32_t of)
{
	return (smlm_board.units[smlm_board.devices[of].unit].pins[0]);
}

/* The first output of the pad in the board's table, or false when it has none. */
static bool
output_on(uint32_t pad, uint32_t *output)
{
	for (uint32_t of = 0; of < smlm_board.device_count; of++)
		if (is_output(of) && pad_of(of) == pad) {
			*output = of;
			return (true);
		}
	return (fail("no output of the board on the pad", pad));
}

/* Every entry of the board's table makes its wave on its pad and on no other. */
static bool
every_entry(void)
{
	uint32_t entries = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		if (!is_output(i))
			continue;
		if (i >= ENTRIES)
			return (fail("more entries than places", i));
		entries++;
		begin(i, SMLM_KINDS_END_Pwm_output_release);
		if (driven(pad_of(i)))
			return (fail("driven before a set", i));
		if (!set(i, 100000, 25000) || !makes(pad_of(i), 100000, 25000))
			return (fail("the wave of entry", i));
		for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
			if (pad != pad_of(i) && driven(pad))
				return (fail("another pad driven", pad));
		finish(i);
		if (driven(pad_of(i)))
			return (fail("driven after its end", i));
	}
	smlm_port_test_value(CASE, "entries", entries);
	return (true);
}

static bool
waves(void)
{
	static const struct { int32_t period, high; } asked[] = {
		{ 1000, 500 }, { 1000, 104 }, { 20000, 19904 },
		{ 1000000, 250000 }, { 2272727, 1136363 },
		{ 20000000, 1000000 }, { 20000000, 1500000 },
		{ 20000000, 2000000 },
		{ SMLM_RP2_WAVE_GREATEST_NS, SMLM_RP2_WAVE_GREATEST_NS / 2 } };

	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	for (uint32_t i = 0; i < sizeof(asked) / sizeof(asked[0]); i++) {
		if (!set(entry, asked[i].period, asked[i].high))
			return (fail("refused", i));
		settle(300000);
		if (!makes(PAD, (uint32_t)asked[i].period,
		    (uint32_t)asked[i].high))
			return (false);
		smlm_port_test_value(CASE, "asked, period ns",
		    (uint32_t)asked[i].period);
		smlm_port_test_value(CASE, "found, period ns",
		    ns_in(high_cycles(1) + low_cycles(1)));
		smlm_port_test_value(CASE, "asked, high ns",
		    (uint32_t)asked[i].high);
		smlm_port_test_value(CASE, "found, high ns",
		    ns_in(high_cycles(1)));
	}
	finish(entry);
	return (true);
}

/*
 * The high time goes up and down while the wave runs: every pulse has the width
 * of one that was set, no pulse goes back to an older one, and no period changes.
 */
static bool
high_sweep(void)
{
	enum { PERIOD = 20000, STEP = 400, STEPS = 48 };
	uint32_t pulses, at = 1;

	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	if (!set(entry, PERIOD, STEP))
		return (fail("refused", 0));
	settle(200);
	sampler_start(PAD);
	for (int32_t i = 1; i <= STEPS; i++) {
		if (!set(entry, PERIOD, i * STEP))
			return (fail("refused", (uint32_t)i));
		/* No multiple of the period, so the calls fall anywhere in it. */
		settle(67);
	}
	settle(200);
	pulses = sampler_stop() / 2;
	for (uint32_t i = 0; i < pulses; i++) {
		while (at < STEPS &&
		    !close_to(high_cycles(i), at * STEP, PERIOD))
			at++;
		if (!close_to(high_cycles(i), at * STEP, PERIOD))
			return (fail("a pulse of neither width, cycles",
			    high_cycles(i)));
		if (!close_to(high_cycles(i) + low_cycles(i), PERIOD, PERIOD))
			return (fail("a period of a high sweep, cycles",
			    high_cycles(i) + low_cycles(i)));
	}
	if (at != STEPS)
		return (fail("the sweep's last width", at));
	smlm_port_test_value(CASE, "pulses of a high sweep", pulses);
	finish(entry);
	return (true);
}

/*
 * The cycles of the load between a wave of the one period, whose last pulse this is,
 * and a wave of the other: those that the pad was low beside the rest of the old
 * period and the count that the new wave begins with.
 */
static uint32_t
load_cycles(uint32_t pulse, uint32_t old_ns, uint32_t new_ns)
{
	const uint32_t waves = period_cycles(old_ns) + count_cycles(new_ns);
	const uint32_t low = high_cycles(pulse) + low_cycles(pulse);

	return (low > waves ? low - waves : 0);
}

typedef struct wave {
	uint32_t	period, high;
} wave_t;

static bool
start(wave_t wave)
{
	return (set(entry, (int32_t)wave.period, (int32_t)wave.high));
}

/*
 * The times seen are pulses of one wave and then of the other, each whole;
 * of_first says how many are the first's.
 */
static bool
one_then_other(uint32_t pulses, wave_t first, wave_t other, uint32_t *of_first)
{
	uint32_t i = 0;

	while (i < pulses && close_to(high_cycles(i), first.high, first.period) &&
	    (i + 1 == pulses || close_to(high_cycles(i) + low_cycles(i),
	    first.period, first.period)))
		i++;
	/* The first wave's last pulse, with the low time of the load. */
	if (i < pulses && close_to(high_cycles(i), first.high, first.period)) {
		if (high_cycles(i) + low_cycles(i) <
		    period_cycles(first.period))
			return (fail("a period cut short, cycles",
			    high_cycles(i) + low_cycles(i)));
		i++;
	}
	*of_first = i;
	for (; i < pulses; i++)
		if (!close_to(high_cycles(i), other.high, other.period) ||
		    !close_to(high_cycles(i) + low_cycles(i), other.period,
		    other.period))
			return (fail("a pulse of neither wave, cycles",
			    high_cycles(i)));
	return (*of_first < pulses || fail("the wave set last never came", 0));
}

/*
 * Waves of other periods and dividers, one after the other: every pulse is whole
 * and of the wave that ran or of the one that was set, and what is low between
 * two waves is the time of a load; or, seldom, that and one more period of the
 * old wave, where the set met the period's end.  Of a wave whose period is no longer
 * than a load, the two are not told apart: it is held to both and counts for neither.
 */
static bool
period_sweep(void)
{
	static const wave_t wave[] = { { 1000, 504 }, { 700000, 90000 },
		{ 1000, 304 }, { 1400000, 30000 }, { 1200, 800 },
		{ 30000, 21000 }, { 2500000, 400000 }, { 600000, 590000 },
		{ 1000, 904 }, { 20000000, 1500000 } };
	enum { WAVES = sizeof(wave) / sizeof(wave[0]), ROUNDS = 30, MET = 3 };
	uint32_t pulses = 0, longest = 0, met = 0;

	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	for (uint32_t round = 0; round < ROUNDS * WAVES; round++) {
		const wave_t from = wave[round % WAVES],
		    to = wave[(round + 1) % WAVES];
		const uint32_t period = period_cycles(from.period);
		const bool told = period > LOAD_CYCLES;
		uint32_t count, of_first, load;

		if (round == 0 && !start(from))
			return (fail("refused", round));
		settle(2 * from.period / 1000 + 100);
		sampler_start(PAD);
		/* A pulse seen, and then anywhere in a period. */
		if (!see(1, 3 * from.period / 1000 + 100))
			return (fail("no pulse of the wave that runs", round));
		settle(from.period / 1000 * (round / WAVES % 10) / 10);
		if (!start(to))
			return (fail("refused", round));
		settle(2 * from.period / 1000 + 3 * to.period / 1000 + 20);
		count = sampler_stop() / 2;
		pulses += count;
		if (!one_then_other(count, from, to, &of_first))
			return (fail("the round", round));
		if (of_first == 0)
			return (fail("no pulse of the wave that ran", round));
		load = load_cycles(of_first - 1, from.period, to.period);
		if (load > LOAD_CYCLES && load > period) {
			load -= period;
			met += told;
		}
		if (load > LOAD_CYCLES)
			return (fail("a low between waves, cycles", load));
		if (told && load > longest)
			longest = load;
	}
	smlm_port_test_value(CASE, "pulses of a period sweep", pulses);
	smlm_port_test_value(CASE, "longest load between waves, cycles", longest);
	smlm_port_test_value(CASE, "waves that waited a period more", met);
	finish(entry);
	return (met <= MET || fail("too many waited a period more", met));
}

/*
 * Two sets within one period: nothing of the first is seen, and the second waits
 * no longer than it would alone.
 */
static bool
replaced(void)
{
	static const wave_t runs = { 5000000, 60000 },
	    never = { 3000000, 200000 };
	static const wave_t last[] = { { 700000, 90000 }, { 700000, 0 },
		{ 700000, 700000 } };

	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	for (uint32_t i = 0; i < 3; i++) {
		uint32_t count, of_first;

		if (!start(runs))
			return (fail("refused", i));
		settle(12000);
		sampler_start(PAD);
		if (!see(1, 11000))
			return (fail("no pulse of the wave that runs", i));
		if (!start(never) || !start(last[i]))
			return (fail("refused", i));
		/* The rest of the period and the load, and no period more. */
		settle(i == 0 ? 12000 : 5300);
		count = sampler_stop();
		if (i == 0) {
			if (!one_then_other(count / 2, runs, last[0], &of_first))
				return (fail("a set that was replaced", i));
			if (of_first != 1 ||
			    load_cycles(0, runs.period, last[0].period) >
			    LOAD_CYCLES)
				return (fail("a replaced load waits, pulses",
				    of_first));
		} else if (!steady(PAD, last[i].high != 0, 1000) ||
		    count > 2 || !close_to(high_cycles(0), runs.high,
		    runs.period)) {
			return (fail("a set replaced by a level, times", count));
		}
	}
	finish(entry);
	return (true);
}

/*
 * The first pulse of a wave is whole, on a pad that was released and on one that was
 * held at each level: the sampler waits for it before the wave is set.
 */
static bool
first_pulses(void)
{
	static const wave_t wave[] = { { 1000, 504 }, { 20000, 5000 },
		{ 700000, 90000 }, { 20000000, 1500000 } };
	enum { RELEASED, HELD_LOW, HELD_HIGH, BEFORE };
	/* No wave's here: a wave of the same period takes the level's place at once. */
	enum { HELD_PERIOD = 300000 };

	for (uint32_t i = 0; i < sizeof(wave) / sizeof(wave[0]); i++)
		for (uint32_t before = 0; before < BEFORE; before++) {
			begin(entry, SMLM_KINDS_END_Pwm_output_release);
			if (before != RELEASED && !set(entry, HELD_PERIOD,
			    before == HELD_HIGH ? HELD_PERIOD : 0))
				return (fail("refused", i));
			settle(1500);
			sampler_start(PAD);
			if (!start(wave[i]) ||
			    !next_pulses(wave[i].period, wave[i].high))
				return (fail("the first pulse, after", before));
		}
	finish(entry);
	return (true);
}

/* The pad's voltage in counts of the converter's 4,095, pulled up or down. */
static uint32_t
pulled(bool up)
{
	hw_write_masked(&pads_bank0_hw->io[ANALOG_PAD], up ?
	    PADS_BANK0_GPIO0_PUE_BITS : PADS_BANK0_GPIO0_PDE_BITS,
	    PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS |
	    PADS_BANK0_GPIO0_IE_BITS);
	settle(200);
	return (smlm_analog_count(ANALOG_INPUT, SMLM_ANALOG_PART));
}

/*
 * What an end leaves on the pad, read by the converter with the pad's input off: a
 * pad that is released follows the pulls of the test, and one at a level stays
 * there under the pull the other way.
 */
static bool
ends_by_converter(void)
{
	enum { LOW_MOST = 250, HIGH_LEAST = 3100 };
	static const struct { uint8_t end; bool low_under_up, high_under_down; }
	    left[] = {
		{ SMLM_KINDS_END_Pwm_output_release, false, false },
		{ SMLM_KINDS_END_Pwm_output_low, true, false },
		{ SMLM_KINDS_END_Pwm_output_high, false, true } };
	uint32_t output;

	if (!output_on(ANALOG_PAD, &output))
		return (false);
	adc_hw->cs = ADC_CS_EN_BITS;
	while ((adc_hw->cs & ADC_CS_READY_BITS) == 0)
		continue;
	for (uint32_t i = 0; i < sizeof(left) / sizeof(left[0]); i++) {
		uint32_t up, down;

		begin(output, left[i].end);
		if (!set(output, 20000, 10000))
			return (fail("refused", i));
		settle(200);
		finish(output);
		up = pulled(true);
		down = pulled(false);
		smlm_port_test_value(CASE, "after an end, pulled up, counts", up);
		smlm_port_test_value(CASE, "after an end, pulled down, counts", down);
		if (left[i].low_under_up ? up > LOW_MOST : up < HIGH_LEAST)
			return (fail("under a pull-up after the end", left[i].end));
		if (left[i].high_under_down ? down < HIGH_LEAST : down > LOW_MOST)
			return (fail("under a pull-down after the end", left[i].end));
	}
	smlm_pin_release(ANALOG_PAD);
	return (true);
}

/* What the pad does at the end of its holder, and after it. */
static bool
ends(void)
{
	static const struct { uint8_t end; bool high; } held[] = {
		{ SMLM_KINDS_END_Pwm_output_low, false },
		{ SMLM_KINDS_END_Pwm_output_high, true } };

	for (uint32_t i = 0; i < 2; i++) {
		begin(entry, held[i].end);
		if (!set(entry, 20000, 10000) || !makes(PAD, 20000, 10000))
			return (fail("before the end", i));
		finish(entry);
		if (!steady(PAD, held[i].high, 1000))
			return (fail("the level of the end", i));
		/* The next incarnation asks for the same wave. */
		if (!set(entry, 20000, 10000) || !makes(PAD, 20000, 10000))
			return (fail("the last wave again", i));
		/* An end while a load is due. */
		if (!set(entry, 1000000, 10000))
			return (fail("refused", i));
		finish(entry);
		if (!steady(PAD, held[i].high, 3000))
			return (fail("the level after a load that was due", i));
	}
	begin(entry, SMLM_KINDS_END_Pwm_output_hold);
	if (!set(entry, 20000, 10000) || !makes(PAD, 20000, 10000))
		return (fail("before hold", 0));
	finish(entry);
	if (!makes(PAD, 20000, 10000) || !set(entry, 700000, 90000))
		return (fail("under hold", 0));
	finish(entry);
	settle(100);
	if (!makes(PAD, 700000, 90000))
		return (fail("a load that was due under hold", 0));
	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	if (driven(PAD))
		return (fail("driven after release", 0));
	return (true);
}

/* A high time of 0 and of the period, whatever the period and what ran before. */
static bool
levels(void)
{
	for (uint32_t i = 0; i < 2; i++) {
		const bool high = i == 1;

		begin(entry, SMLM_KINDS_END_Pwm_output_release);
		if (!set(entry, 20000, high ? 20000 : 0))
			return (fail("refused", i));
		settle(1000);
		if (!steady(PAD, high, 3000))
			return (fail("a level first", i));
		if (!set(entry, 700000, high ? 700000 : 0) ||
		    !steady(PAD, high, 3000))
			return (fail("the same level at another period", i));
		if (!set(entry, 20000, 5000))
			return (fail("refused", i));
		settle(1000);
		if (!makes(PAD, 20000, 5000))
			return (fail("a wave after a level", i));
		if (!set(entry, 700000, high ? 700000 : 0))
			return (fail("refused", i));
		settle(100);
		if (!steady(PAD, high, 3000))
			return (fail("a level after a wave", i));
	}
	finish(entry);
	return (true);
}

/* What is refused leaves the wave as it was. */
static bool
refusals(void)
{
	static const struct { int32_t period, high; } refused[] = {
		{ 999, 500 }, { SMLM_RP2_WAVE_GREATEST_NS + 1, 0 },
		{ INT32_MAX, INT32_MAX },
		{ INT32_MIN, INT32_MIN }, { -1, -1 }, { 0, 0 }, { 0, -1 },
		{ 1000, -1 }, { 1000, 1001 }, { 1000, INT32_MAX },
		{ 1000, INT32_MIN }, { 1000, 3 }, { 1000, 997 },
		{ SMLM_RP2_WAVE_GREATEST_NS, 1 },
		{ SMLM_RP2_WAVE_GREATEST_NS, SMLM_RP2_WAVE_GREATEST_NS - 1 } };

	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	if (!set(entry, 20000, 5000))
		return (fail("refused", 0));
	for (uint32_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++)
		if ((uint32_t)set_wave(entry, refused[i].period,
		    refused[i].high) != SMLM_KINDS_ERROR_Pwm_output_set_Range)
			return (fail("not refused", i));
	if (!makes(PAD, 20000, 5000))
		return (fail("after what was refused", 0));
	finish(entry);
	return (true);
}

/* The most cycles of a call that loads and of one that changes the level. */
static bool
costs(void)
{
	enum { MOST = 1000 };
	uint32_t loaded = 0, changed = 0;

	smlm_rp2_cycles_begin();
	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	for (int32_t i = 0; i < 200; i++) {
		const bool load = i % 2 == 0;
		const int32_t period = 1000000 + i / 2 * 100000;
		uint32_t cycles = smlm_rp2_cycles();

		(void)set_wave(entry, period, 300000 + i * 1000);
		cycles = smlm_rp2_cycles_between(cycles, smlm_rp2_cycles());
		if (load && cycles > loaded)
			loaded = cycles;
		if (!load && cycles > changed)
			changed = cycles;
		settle((uint32_t)period / 1000 * 2 + 1000);
	}
	finish(entry);
	smlm_port_test_value(CASE, "most cycles of a set, a new period", loaded);
	smlm_port_test_value(CASE, "most cycles of a set, a high time", changed);
	return ((loaded <= MOST && changed <= MOST) ||
	    fail("a set takes more cycles", loaded));
}

/* The controller has the priorities of the table, by which the stack is bounded. */
static bool
priorities(void)
{
	for (uint32_t line = 0; line < SMLM_CORE_LINES; line++)
		if (smlm_core_line_priority(line) != smlm_rp2_priorities[line])
			return (fail("a line's priority", line));
	return (true);
}

/*
 * An engine is given up while the slice still has to wrap to load the last wave: its
 * memory changes no more, though the next engine has an output on another slice, and
 * so the interrupt of them all.  That output makes its wave, and so does then the
 * first one.
 */
static bool
given_up(void)
{
	static smlm_rp2_output_t spoiled;
	uint32_t other = 0;

	while (!is_output(other) || SMLM_CHIP_PWM_COUNTER_OF(pad_of(other)) ==
	    SMLM_CHIP_PWM_COUNTER_OF(PAD))
		other++;
	begin(entry, SMLM_KINDS_END_Pwm_output_hold);
	if (!set(entry, 100000000, 50000000))
		return (fail("refused", 0));
	settle(1000);
	if (!set(entry, 20000000, 10000000) || !places[entry].due)
		return (fail("no load is due", 0));
	finish(entry);
	smlm_port_test_quiesce();
	memset(&spoiled, 0xA5, sizeof(spoiled));
	memcpy(&places[entry], &spoiled, sizeof(spoiled));
	begin(other, SMLM_KINDS_END_Pwm_output_release);
	settle(250000);
	if (memcmp(&places[entry], &spoiled, sizeof(spoiled)) != 0)
		return (fail("the memory of an engine that was given up", entry));
	if (!set(other, 100000, 25000) || !makes(pad_of(other), 100000, 25000))
		return (fail("the wave of another slice", other));
	finish(other);
	begin(entry, SMLM_KINDS_END_Pwm_output_release);
	if (!set(entry, 100000, 25000) || !makes(PAD, 100000, 25000))
		return (fail("the wave of the next engine", entry));
	finish(entry);
	return (true);
}

/*
 * An engine with the first output is given up, whose wave ended under end, and the next
 * engine has the other output, of the same slice.  A pad that the wave was held on is
 * released at that configuration, and one at a level of the processor's stays driven;
 * and the other's wave moves neither.
 */
static bool
in_turn(uint32_t first, uint32_t end, uint32_t next)
{
	const bool kept = end != SMLM_KINDS_END_Pwm_output_hold;
	const uint32_t pad = pad_of(first);
	uint64_t until;
	bool high;

	begin(first, end);
	if (!set(first, 100000, 25000) || !makes(pad, 100000, 25000))
		return (fail("the first engine's wave, pad", pad));
	finish(first);
	smlm_port_test_quiesce();
	begin(next, SMLM_KINDS_END_Pwm_output_release);
	if (driven(pad) != kept)
		return (fail(kept ? "a level that is gone, pad" :
		    "driven behind its engine, pad", pad));
	if (!set(next, 200000, 150000) || !makes(pad_of(next), 200000, 150000))
		return (fail("the wave of the next engine, pad", pad_of(next)));
	listen(pad);
	high = (smlm_rp2_pin_levels() >> pad & 1u) != 0;
	until = smlm_rp2_now_us() + 1000;
	while (smlm_rp2_now_us() < until)
		if (pad_is_high(pad) != high || driven(pad) != kept)
			return (fail("moves under another's wave, pad", pad));
	finish(next);
	smlm_pin_release(pad);
	return (true);
}

/* Each two entries of one slice on two pads, in both orders. */
static bool
slice_changes_pads(void)
{
	uint32_t pairs = 0;

	for (uint32_t i = 0; i < smlm_board.device_count; i++)
		for (uint32_t j = 0; j < smlm_board.device_count; j++) {
			if (!is_output(i) || !is_output(j) ||
			    pad_of(i) == pad_of(j) ||
			    SMLM_CHIP_PWM_COUNTER_OF(pad_of(i)) !=
			    SMLM_CHIP_PWM_COUNTER_OF(pad_of(j)))
				continue;
			pairs++;
			if (!in_turn(i, SMLM_KINDS_END_Pwm_output_hold, j) ||
			    !in_turn(i, SMLM_KINDS_END_Pwm_output_low, j))
				return (false);
		}
	smlm_port_test_value(CASE, "pairs of entries of one slice", pairs);
	return (pairs != 0 || fail("no pair of entries of one slice", 0));
}

/* Whether the slice's output that the pad selects is high, driven or not. */
static bool
given_high(uint32_t pad)
{
	return ((io_bank0_hw->io[pad].status &
	    IO_BANK0_GPIO0_STATUS_OUTTOPAD_BITS) != 0);
}

/*
 * Whether a stopped slice takes a level that is written at once or when it wraps:
 * said, and nothing rests on it, since the driver is right by either.  The pad selects
 * the slice with its output off, so that no pad is driven.  The slice stands at a count
 * below the new level, and then runs, too slowly to wrap before the second look.
 */
static bool
stopped_slice(void)
{
	enum { LAST = 99, LEVEL = 60, COUNT = 10, DIVIDER = 255 };
	pwm_slice_hw_t *const slice = &pwm_hw->slice[SMLM_CHIP_PWM_COUNTER_OF(PAD)];
	uint64_t until;
	bool stopped, running;

	slice->csr = 0;
	slice->div = DIVIDER << PWM_CH0_DIV_INT_LSB;
	slice->top = LAST;
	slice->ctr = 0;
	slice->cc = 0;
	slice->csr = PWM_CH0_CSR_EN_BITS;
	settle(1000);
	slice->csr = 0;
	slice->ctr = COUNT;
	io_bank0_hw->io[PAD].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PWM_A_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB |
	    IO_BANK0_GPIO0_CTRL_OEOVER_VALUE_DISABLE <<
	    IO_BANK0_GPIO0_CTRL_OEOVER_LSB;
	if (given_high(PAD))
		return (fail("a level of 0 is high", 0));
	slice->cc = LEVEL << (PAD % 2 == 0 ? PWM_CH0_CC_A_LSB : PWM_CH0_CC_B_LSB);
	settle(2);
	stopped = given_high(PAD);
	slice->csr = PWM_CH0_CSR_EN_BITS;
	/* Some ten counts of the 89 to the wrap. */
	settle(20);
	running = given_high(PAD);
	until = smlm_rp2_now_us() + 1000;
	while (!given_high(PAD))
		if (smlm_rp2_now_us() > until)
			return (fail("the level never comes", 0));
	slice->csr = 0;
	smlm_pin_release(PAD);
	smlm_port_test_value(CASE, "a stopped slice takes a level, stopped", stopped);
	smlm_port_test_value(CASE, "a stopped slice takes a level, before a wrap", running);
	return (true);
}

/* No device interrupts here. */
void
smlm_port_test_device_irq(void)
{
}

bool
smlm_port_test_run(void)
{
	return (smlm_port_test_report(CASE, output_on(PAD, &entry) &&
	    priorities() && stopped_slice() && ends_by_converter() &&
	    every_entry() && waves() && high_sweep() && period_sweep() &&
	    first_pulses() && replaced() && ends() && levels() &&
	    refusals() && costs() && given_up() &&
	    slice_changes_pads()));
}
