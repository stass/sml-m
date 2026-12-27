/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The RP2350's test firmware of the start, one build for each case, each a
 * run on the console.  The ready line carries the reasons of the reset that
 * the start found.
 *
 * facts        the chip and its core as the start leaves them, each held to what it
 *              must be: on an Arm core the stack's limit, the coprocessors and the
 *              vector table, on a RISC-V core the closed region below the stack, the
 *              table of traps and the count of cycles, and on both the pads at rest
 *              and the clocks.  The reader holds two more: the
 *              microsecond counter before and after a pause to the host's time, and
 *              the checksum of an image in flash, read there, to the file's.
 * nested       makes a line pending whose handler makes the next priority's pending,
 *              and so on, over and over beside a sum that the main code keeps in its
 *              registers: each handler must run inside the one before, and the sum
 *              come out as it does with no interrupt.  On a RISC-V core, whose entry
 *              saves what a handler may change, the same with a known word in each
 *              of those registers, which must be there after.
 * hang         spins with interrupts enabled, unfed.
 * hang_masked  spins with interrupts masked.
 * fault        a case of the shared fault record (fault_cases.h), which the
 *              handler writes on a stack of its own, or on a RISC-V core on the
 *              main one from its top, before it forces the reset.  With SMLM_RP2350_SEED_EARLY_FAULT the fault comes before the
 *              console has started, so no record gets out and the watchdog ends it.
 *
 * Each ends in a reset of the watchdog: facts by its run deadline.  The boot
 * ROM then starts the firmware in flash; when that is one of this start's, or
 * there is none, the board ends in the ROM's loader.
 */

#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sysinfo.h"
#ifndef __riscv
#include "hardware/structs/m33.h"
#endif
#include "hardware/sync.h"

#include "chip_registers.h"
#include "core.h"
#include "fault.h"
#include "fault_cases.h"
#include "rp2.h"
#include "run_line.h"

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

/* What the last lines need to reach the host. */
#define DRAIN_US	200000u

/*
 * Waits for a time, and moves the console on where no interrupt does.  There
 * it feeds nothing, since the counter may stand.
 */
[[maybe_unused]] static void
wait_us(uint64_t time, bool masked)
{
	const uint64_t from = smlm_rp2_now_us();

	while (smlm_rp2_now_us() - from < time) {
		if (masked)
			smlm_rp2_usb();
		else
			smlm_rp2_feed();
	}
}

#ifdef SMLM_RP2350_CASE_facts

#include "facts.h"

/* Between the counter's two readings, which the host holds to its own time. */
#define PAUSE_US	10000000u

extern uint32_t smlm_rp2_stack_limit[];
extern const uint8_t smlm_rp2350_image_start[];
extern const uint8_t smlm_rp2350_image_end[];
extern uint8_t smlm_rp2_arena_start[];
extern uint8_t smlm_rp2_arena_end[];

/*
 * A clock by the chip's own counter of it, in kHz, which measures against
 * clk_ref; what holds clk_ref itself is the host's look at the microsecond
 * counter, whose tick it makes.
 */
static void
hold_clock(const char *name, uint32_t source, uint32_t khz)
{
	const uint32_t found = frequency_count_khz(source);

	hold(name, found, found + khz / 1000 >= khz && found <= khz + khz / 1000);
}

static uint32_t
pads_off_rest(void)
{
	uint32_t others = 0;

	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		others += pads_bank0_hw->io[pad] != SMLM_CHIP_PAD_REST;
	return (others);
}

#ifndef __riscv
static void
hold_core(void)
{
	uint32_t limit;

	__asm__ volatile ("mrs %0, msplim" : "=r"(limit));
	hold("stack limit", limit, limit == (uintptr_t)smlm_rp2_stack_limit);
	hold("coprocessors on", m33_hw->cpacr,
	    m33_hw->cpacr == SMLM_CORE_FPU_ALONE);
	hold("vector table", m33_hw->vtor,
	    m33_hw->vtor == (uintptr_t)smlm_rp2350_image_start);
}
#else
/* The time over which the count of cycles is held to the microsecond counter. */
#define COUNTED_US	50000u

static void
hold_core(void)
{
	const uintptr_t lowest = (uintptr_t)smlm_rp2_stack_limit;
	const uint32_t region = smlm_hazard3_region((const void *)(lowest -
	    SMLM_CORE_GUARD_BYTES), SMLM_CORE_GUARD_BYTES);
	const uint32_t cycles_due = SYS_CLK_HZ / 1000000u * COUNTED_US;
	uint32_t held, cycles, instructions, traps;

	held = smlm_hazard3_read(RVCSR_PMPADDR0_OFFSET);
	hold("closed region", held, held == region);
	held = smlm_hazard3_read(RVCSR_PMPCFG0_OFFSET);
	hold("closed how", held, held == SMLM_HAZARD3_CLOSED);
	traps = smlm_hazard3_read(RVCSR_MTVEC_OFFSET);
	hold("table of traps", traps,
	    traps == ((uintptr_t)smlm_hazard3_traps | 1u));
	cycles = smlm_hazard3_read(RVCSR_MCYCLE_OFFSET);
	instructions = smlm_hazard3_read(RVCSR_MINSTRET_OFFSET);
	wait_us(COUNTED_US, false);
	cycles = smlm_hazard3_read(RVCSR_MCYCLE_OFFSET) - cycles;
	instructions = smlm_hazard3_read(RVCSR_MINSTRET_OFFSET) - instructions;
	/* Of the two edges of the counter one may be almost a tick late. */
	hold("cycles in 50 ms", cycles,
	    cycles + cycles_due / 100 >= cycles_due &&
	    cycles <= cycles_due + cycles_due / 100);
	hold("instructions", instructions,
	    instructions > 0 && instructions <= cycles);
}
#endif

static smlm_run_result_t
run_case(void)
{
	const uint8_t *const image = smlm_rp2350_image_start;
	const uint32_t bytes = (uint32_t)(smlm_rp2350_image_end - image);

	say("chip id", sysinfo_hw->chip_id);
	say("package", sysinfo_hw->package_sel);
	hold_core();
	hold("pads not at rest", pads_off_rest(), pads_off_rest() == 0);
	hold_clock("clk_sys kHz", CLOCKS_FC0_SRC_VALUE_CLK_SYS, 150000);
	hold_clock("clk_peri kHz", CLOCKS_FC0_SRC_VALUE_CLK_PERI, 150000);
	hold_clock("clk_usb kHz", CLOCKS_FC0_SRC_VALUE_CLK_USB, 48000);
	hold_clock("clk_adc kHz", CLOCKS_FC0_SRC_VALUE_CLK_ADC, 48000);
	say("arena bytes", (uint32_t)(smlm_rp2_arena_end - smlm_rp2_arena_start));
	say("image at", (uint32_t)(uintptr_t)image);
	say("image bytes", bytes);
	/* An image in SRAM has written its data by now. */
	if ((uintptr_t)image < SRAM_BASE)
		say("image crc", smlm_run_crc_end(smlm_run_crc_add(
		    smlm_run_crc_begin(), image, bytes)));
	say("counter us", (uint32_t)smlm_rp2_now_us());
	wait_us(PAUSE_US, false);
	say("counter us", (uint32_t)smlm_rp2_now_us());
	return (every_fact_holds ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED);
}

#elif defined(SMLM_RP2350_CASE_nested)

#include "facts.h"
#include "timer.h"

enum {
	ROUNDS = 200000,
	DEPTHS = 3,
	/* The looks at a nested handler's count before it is missing. */
	LOOKS = 100,
};

/* A line of each priority that a handler of the firmware's own can have. */
static const uint32_t line_of[DEPTHS] = {
	IO_IRQ_BANK0,
	SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_DEVICE),
	SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_ENGINE),
};
static volatile uint32_t inside;	/* handlers that have not ended */
static volatile uint32_t served[DEPTHS];
static volatile uint32_t out_of_order;

/*
 * Runs in the handler at depth, inside those before it, and does not end before the
 * next has been served.
 */
static void
nest(uint32_t depth)
{
	if (inside != depth)
		out_of_order++;
	inside = depth + 1;
	if (depth + 1 < DEPTHS) {
		const uint32_t before = served[depth + 1];

		smlm_core_line_pend(line_of[depth + 1]);
		for (uint32_t i = 0; i < LOOKS && served[depth + 1] == before;
		    i++)
			;
		if (served[depth + 1] != before + 1)
			out_of_order++;
	}
	inside = depth;
	served[depth]++;
}

void
smlm_rp2_input_irq(void)
{
	nest(0);
}

void
smlm_rp2_device_irq(void)
{
	nest(1);
}

void
smlm_rp2_alarm_irq(void)
{
	nest(2);
}

/* A sum over rounds, each with an interrupt inside it or none. */
[[gnu::noinline]] static uint32_t
sum(bool interrupted)
{
	uint32_t a = 1, b = 2, c = 3, d = 5, e = 7, f = 11, g = 13, h = 17;

	for (uint32_t i = 0; i < ROUNDS; i++) {
		if (interrupted)
			smlm_core_line_pend(line_of[0]);
		a += b ^ i;
		b = b * 5 + c;
		c ^= d << 3;
		d += e >> 1;
		e = e * 3 + f;
		f ^= g + a;
		g += h << 2;
		h = h * 7 + a;
		if (i % 1024 == 0)
			smlm_rp2_feed();
	}
	return (a ^ b ^ c ^ d ^ e ^ f ^ g ^ h);
}

#ifdef __riscv
/*
 * Fills each register that a handler may change with a word of its own, has the lines
 * served, and gives the bits in which any of them differs after.
 */
static uint32_t
registers_lost(void)
{
#define EACH(of)							\
	of(ra, 0x101) of(t0, 0x102) of(t1, 0x103) of(t2, 0x104)		\
	of(a0, 0x105) of(a1, 0x106) of(a2, 0x107) of(a3, 0x108)		\
	of(a4, 0x109) of(a5, 0x10a) of(a6, 0x10b) of(a7, 0x10c)		\
	of(t3, 0x10d) of(t4, 0x10e) of(t5, 0x10f) of(t6, 0x110)
#define FILL(register, word)	"li	" #register ", " #word "\n"
#define COMPARE(register, word)						\
	"xori	" #register ", " #register ", " #word "\n"		\
	"or	%[lost], %[lost], " #register "\n"
	uint32_t lost = 0;

	__asm__ volatile (
	    EACH(FILL)
	    "csrs	%[force], %[line]\n"
	    "nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\n"
	    EACH(COMPARE)
	    : [lost] "+r"(lost)
	    : [force] "i"(RVCSR_MEIFA_OFFSET),
	      [line] "r"(SMLM_HAZARD3_LINE(line_of[0]))
	    : "ra", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "a0", "a1", "a2",
	      "a3", "a4", "a5", "a6", "a7", "memory");
#undef COMPARE
#undef FILL
#undef EACH
	return (lost);
}
#endif

static smlm_run_result_t
run_case(void)
{
	const uint32_t due = sum(false);
	uint32_t rounds = ROUNDS;
#ifdef __riscv
	uint32_t lost = 0;
#endif
	uint32_t found;

	for (uint32_t i = 0; i < DEPTHS; i++)
		smlm_core_line_on(line_of[i]);
	found = sum(true);
	hold("sum", found, found == due);
#ifdef __riscv
	for (uint32_t i = 0; i < ROUNDS; i++) {
		lost |= registers_lost();
		if (i % 1024 == 0)
			smlm_rp2_feed();
	}
	hold("registers lost", lost, lost == 0);
	rounds += ROUNDS;
#endif
	for (uint32_t i = 0; i < DEPTHS; i++)
		hold("served", served[i], served[i] == rounds);
	hold("out of order", out_of_order, out_of_order == 0);
	return (every_fact_holds ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED);
}

#elif defined(SMLM_RP2350_CASE_hang) || defined(SMLM_RP2350_CASE_hang_masked)

static smlm_run_result_t
run_case(void)
{
	smlm_rp2_run_out("hangs from here on");
	wait_us(DRAIN_US, false);
#ifdef SMLM_RP2350_CASE_hang_masked
	smlm_core_mask();
#endif
	for (;;)
		;
}

#elif defined(SMLM_RP2350_CASE_fault)

#ifndef __riscv
/* The stack that the handler of a fault writes its record on. */
[[gnu::section(".fault_stack"), gnu::used, gnu::aligned(8)]]
static uint8_t fault_stack[2048];
#endif

/* Every line that a run was given is whole, so the record begins on its own. */
void
smlm_fault_begin(void)
{
}

void
smlm_fault_say(const char *line)
{
	smlm_rp2_run_out(line);
}

[[noreturn]] void
smlm_fault_end(void)
{
	smlm_rp2_run_end(SMLM_RUN_RESULT_FAULTED, 0);
	wait_us(DRAIN_US, true);
	smlm_rp2_force_reset();
}

/*
 * With interrupts masked, so that none is taken on a stack that the case has
 * put in the main one's place.
 */
static smlm_run_result_t
run_case(void)
{
	smlm_core_mask();
	smlm_fault_provoke();
	smlm_core_unmask();
	smlm_rp2_run_out("no fault");
	return (SMLM_RUN_RESULT_FAILED);
}

#else
#error "no SMLM_RP2350_CASE_ for this build"
#endif

void
smlm_rp2_main(void)
{
	smlm_run_result_t result;

#ifdef SMLM_RP2350_SEED_EARLY_FAULT
	smlm_fault_provoke();
#endif
	smlm_rp2_console_init();
	smlm_rp2_run_begin(SMLM_RP2_BUILD);
	result = run_case();
	smlm_rp2_run_end(result, 0);
}
