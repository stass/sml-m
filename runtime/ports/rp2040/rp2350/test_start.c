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
 *              must be: the stack's limit, the coprocessors, the vector table, the
 *              pads at rest and the clocks.  The reader holds two more: the
 *              microsecond counter before and after a pause to the host's time, and
 *              the checksum of an image in flash, read there, to the file's.
 * hang         spins with interrupts enabled, unfed.
 * hang_masked  spins with interrupts masked.
 * fault        a case of the shared fault record (fault_cases.h), which the
 *              handler writes on a stack of its own before it forces the reset.
 *              With SMLM_RP2350_SEED_EARLY_FAULT the fault comes before the
 *              console has started, so no record gets out and the watchdog ends it.
 *
 * Each ends in a reset of the watchdog: facts by its run deadline.  The boot
 * ROM then starts the firmware in flash; when that is one of this start's, or
 * there is none, the board ends in the ROM's loader.
 */

#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/structs/m33.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sysinfo.h"

#include "chip_registers.h"
#include "core.h"
#include "fault.h"
#include "fault_cases.h"
#include "rp2040.h"
#include "run_line.h"

const uint64_t smlm_rp2040_run_deadline_us = SMLM_RP2040_RUN_DEADLINE_US;

/* What the last lines need to reach the host. */
#define DRAIN_US	200000u

/*
 * Waits for a time, and moves the console on where no interrupt does.  There
 * it feeds nothing, since the counter may stand.
 */
static void
wait_us(uint64_t time, bool masked)
{
	const uint64_t from = smlm_rp2040_now_us();

	while (smlm_rp2040_now_us() - from < time) {
		if (masked)
			smlm_rp2040_usb();
		else
			smlm_rp2040_feed();
	}
}

#ifdef SMLM_RP2350_CASE_facts

/* Between the counter's two readings, which the host holds to its own time. */
#define PAUSE_US	10000000u

extern uint32_t smlm_rp2040_stack_limit[];
extern const uint8_t smlm_rp2350_image_start[];
extern const uint8_t smlm_rp2350_image_end[];
extern uint8_t smlm_rp2040_arena_start[];
extern uint8_t smlm_rp2040_arena_end[];

static bool every_fact_holds = true;

/* Writes a line of a name and a number, in hexadecimal and in decimal. */
static void
say(const char *name, uint32_t value)
{
	char text[64];
	size_t at = 0;
	uint32_t place = 1000000000;

	while (*name != '\0' && at < 40)
		text[at++] = *name++;
	text[at++] = ' ';
	text[at++] = '0';
	text[at++] = 'x';
	for (uint32_t i = 0; i < 8; i++)
		text[at++] = "0123456789abcdef"[value >> (28 - 4 * i) & 15];
	text[at++] = ' ';
	while (place > 1 && value / place == 0)
		place /= 10;
	for (; place > 0; place /= 10)
		text[at++] = (char)('0' + value / place % 10);
	text[at] = '\0';
	smlm_rp2040_run_out(text);
}

/* Says a fact, and whether it is what it must be. */
static void
hold(const char *name, uint32_t value, bool holds)
{
	say(name, value);
	if (!holds) {
		every_fact_holds = false;
		smlm_rp2040_run_out("  is not what it must be");
	}
}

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

static smlm_run_result_t
run_case(void)
{
	const uint8_t *const image = smlm_rp2350_image_start;
	const uint32_t bytes = (uint32_t)(smlm_rp2350_image_end - image);
	uint32_t limit;

	say("chip id", sysinfo_hw->chip_id);
	say("package", sysinfo_hw->package_sel);
	__asm__ volatile ("mrs %0, msplim" : "=r"(limit));
	hold("stack limit", limit, limit == (uintptr_t)smlm_rp2040_stack_limit);
	hold("coprocessors on", m33_hw->cpacr,
	    m33_hw->cpacr == SMLM_CORE_FPU_ALONE);
	hold("vector table", m33_hw->vtor, m33_hw->vtor == (uintptr_t)image);
	hold("pads not at rest", pads_off_rest(), pads_off_rest() == 0);
	hold_clock("clk_sys kHz", CLOCKS_FC0_SRC_VALUE_CLK_SYS, 150000);
	hold_clock("clk_peri kHz", CLOCKS_FC0_SRC_VALUE_CLK_PERI, 150000);
	hold_clock("clk_usb kHz", CLOCKS_FC0_SRC_VALUE_CLK_USB, 48000);
	hold_clock("clk_adc kHz", CLOCKS_FC0_SRC_VALUE_CLK_ADC, 48000);
	say("arena bytes", (uint32_t)(smlm_rp2040_arena_end - smlm_rp2040_arena_start));
	say("image at", (uint32_t)(uintptr_t)image);
	say("image bytes", bytes);
	/* An image in SRAM has written its data by now. */
	if ((uintptr_t)image < SRAM_BASE)
		say("image crc", smlm_run_crc_end(smlm_run_crc_add(
		    smlm_run_crc_begin(), image, bytes)));
	say("counter us", (uint32_t)smlm_rp2040_now_us());
	wait_us(PAUSE_US, false);
	say("counter us", (uint32_t)smlm_rp2040_now_us());
	return (every_fact_holds ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED);
}

#elif defined(SMLM_RP2350_CASE_hang) || defined(SMLM_RP2350_CASE_hang_masked)

static smlm_run_result_t
run_case(void)
{
	smlm_rp2040_run_out("hangs from here on");
	wait_us(DRAIN_US, false);
#ifdef SMLM_RP2350_CASE_hang_masked
	__asm__ volatile ("cpsid i");
#endif
	for (;;)
		;
}

#elif defined(SMLM_RP2350_CASE_fault)

/* The stack that the handler of a fault writes its record on. */
[[gnu::section(".fault_stack"), gnu::used, gnu::aligned(8)]]
static uint8_t fault_stack[2048];

/* Every line that a run was given is whole, so the record begins on its own. */
void
smlm_fault_begin(void)
{
}

void
smlm_fault_say(const char *line)
{
	smlm_rp2040_run_out(line);
}

[[noreturn]] void
smlm_fault_end(void)
{
	smlm_rp2040_run_end(SMLM_RUN_RESULT_FAULTED, 0);
	wait_us(DRAIN_US, true);
	smlm_rp2040_force_reset();
}

/*
 * With interrupts masked, so that none is taken on a stack that the case has
 * put in the main one's place.
 */
static smlm_run_result_t
run_case(void)
{
	__asm__ volatile ("cpsid i");
	smlm_fault_provoke();
	__asm__ volatile ("cpsie i");
	smlm_rp2040_run_out("no fault");
	return (SMLM_RUN_RESULT_FAILED);
}

#else
#error "no SMLM_RP2350_CASE_ for this build"
#endif

void
smlm_rp2040_main(void)
{
	smlm_run_result_t result;

#ifdef SMLM_RP2350_SEED_EARLY_FAULT
	smlm_fault_provoke();
#endif
	smlm_rp2040_console_init();
	smlm_rp2040_run_begin(SMLM_RP2040_BUILD);
	result = run_case();
	smlm_rp2040_run_end(result, 0);
}
