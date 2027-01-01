/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The RP2350's maps and its arming of the watchdog, compiled for the chip and
 * run on a Cortex-M33 that is not one: a machine of QEMU's, whose memory
 * stands for the registers.
 *
 * The arming's code is startup's own (chip_start.h).  Each access to a
 * register goes by a call here, which looks at what the accesses before it
 * left, so a watchdog that is armed too early is seen though the rest is
 * written after.  The interrupt controller alone is the machine's own.
 */

#include <stdint.h>

#include "hardware/pwm.h"
#include "hardware/resets.h"
#include "hardware/structs/psm.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/syscfg.h"
#include "hardware/structs/ticks.h"
#include "hardware/structs/watchdog.h"

#include "semihost.h"

typedef struct registers {
	watchdog_hw_t	watchdog;
	resets_hw_t	resets;
	syscfg_hw_t	syscfg;
	ticks_hw_t	ticks;
	psm_hw_t	psm;
	sio_hw_t	sio;
} registers_t;

/* From the start of the machine's memory; the stack comes down from its end. */
#define REGISTERS	((registers_t *)0x30000000u)

static registers_t	*look(void);

#undef watchdog_hw
#undef resets_hw
#undef syscfg_hw
#undef ticks_hw
#undef psm_hw
#undef sio_hw
#define watchdog_hw	(&look()->watchdog)
#define resets_hw	(&look()->resets)
#define syscfg_hw	(&look()->syscfg)
#define ticks_hw	(&look()->ticks)
#define psm_hw		(&look()->psm)
#define sio_hw		(&look()->sio)

#pragma clang diagnostic ignored "-Wunused-function"
/* pico-sdk's map of the counters. */
#pragma clang diagnostic ignored "-Wgnu-statement-expression-from-macro-expansion"
#include "chip_start.h"
#include "core.h"

#define MARK	0x534d4c4du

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

/* Gives a register that the chip alone writes its value. */
static void
answer(io_ro_32 *word, uint32_t value)
{
	*(volatile uint32_t *)(uintptr_t)word = value;
}

/*
 * A block leaves its reset as soon as it is asked to.  The watchdog may be
 * armed only over all that its reset and its count rest on.
 */
static registers_t *
look(void)
{
	registers_t *const r = REGISTERS;
	const bool clocked = (r->resets.reset & RESETS_RESET_SYSCFG_BITS) == 0;

	answer(&r->resets.reset_done, ~r->resets.reset);
	must(clocked || r->syscfg.auxctrl == 0,
	    "the power manager's clock was switched in a block in reset");
	if ((r->watchdog.ctrl & WATCHDOG_CTRL_ENABLE_BITS) == 0)
		return (r);
	must((r->syscfg.auxctrl & 1u) != 0,
	    "armed before the power manager left its reference clock");
	must((r->ticks.ticks[TICK_WATCHDOG].ctrl &
	    TICKS_WATCHDOG_CTRL_ENABLE_BITS) != 0 &&
	    r->ticks.ticks[TICK_WATCHDOG].cycles == 12, "armed before its tick");
	must(r->psm.wdsel == (PSM_WDSEL_BITS & ~(PSM_WDSEL_ROSC_BITS |
	    PSM_WDSEL_XOSC_BITS | PSM_WDSEL_PROC_COLD_BITS)),
	    "armed before what it resets was chosen");
	must(r->watchdog.scratch[4] == MARK, "armed before the mark");
	must(r->watchdog.load == SMLM_CHIP_WATCHDOG_LIMIT,
	    "armed before its limit");
	return (r);
}

static void
test_arming(void)
{
	volatile uint32_t *const words = (volatile uint32_t *)REGISTERS;

	for (uint32_t i = 0; i < sizeof(registers_t) / sizeof(words[0]); i++)
		words[i] = 0;
	/* As a watchdog's reset leaves it. */
	REGISTERS->resets.reset = RESETS_RESET_BITS;
	smlm_chip_arm_watchdog(MARK);
	must((look()->watchdog.ctrl & WATCHDOG_CTRL_ENABLE_BITS) != 0,
	    "not armed");
}

static void
test_pwm_counters(void)
{
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		must(SMLM_CHIP_PWM_COUNTER_OF(pad) == PWM_GPIO_SLICE_NUM(pad) &&
		    SMLM_CHIP_PWM_COUNTER_OF(pad) < SMLM_CHIP_PWM_COUNTERS,
		    "a pad's PWM counter is another");
	must(SMLM_CHIP_PWM_COUNTER_OF(4) == SMLM_CHIP_PWM_COUNTER_OF(5) &&
	    SMLM_CHIP_PWM_COUNTER_OF(4) != SMLM_CHIP_PWM_COUNTER_OF(6),
	    "the pads of one counter");
	must(SMLM_CHIP_PWM_COUNTER_OF(25) == 4, "the counter of pad 25");
}

/*
 * Two pads have one output of a counter where the counter and the half are the same:
 * they lie sixteen pads apart, and eight from pad 32 on.
 */
static void
test_pwm_outputs(void)
{
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		for (uint32_t other = pad + 1; other < SMLM_CHIP_PADS; other++) {
			const bool one = pad % 2 == other % 2 &&
			    SMLM_CHIP_PWM_COUNTER_OF(pad) ==
			    SMLM_CHIP_PWM_COUNTER_OF(other);
			const uint32_t apart = pad < 32 ? 16 : 8;

			must(one == (other - pad == apart &&
			    (pad >= 32 || other < 32)), "the pads of one output");
		}
}

/* Each pad from the first analog one on has an input, and the sensor the next one. */
static void
test_converter(void)
{
	must(SMLM_CHIP_FIRST_ANALOG + SMLM_CHIP_SENSOR_INPUT == SMLM_CHIP_PADS,
	    "the sensor's input");
}

/* A pad's bit in the word of its bank, and in the levels of all. */
static void
test_pads(void)
{
	const uint32_t pad = SMLM_CHIP_PADS - 1;
	const uint32_t bit = 1u << pad % 32;
	registers_t *const r = REGISTERS;

	smlm_chip_set_pad(pad, true);
	smlm_chip_drive_pad(pad);
#ifndef SMLM_RP2350B
	must(r->sio.gpio_set == bit && r->sio.gpio_oe_set == bit,
	    "the pad's bit");
	answer(&r->sio.gpio_in, bit);
#else
	must(r->sio.gpio_hi_set == bit && r->sio.gpio_hi_oe_set == bit &&
	    r->sio.gpio_set == 0 && r->sio.gpio_oe_set == 0,
	    "the bit of a pad above 31");
	/* The highest bits of the word are other pins'. */
	answer(&r->sio.gpio_hi_in, bit | 1u << 31);
#endif
	must(smlm_chip_pad_levels() == (smlm_chip_levels_t)1 << pad,
	    "the pad's level");
	smlm_chip_set_pad(3, false);
	smlm_chip_leave_pad(3);
	must(r->sio.gpio_clr == 8 && r->sio.gpio_oe_clr == 8, "a low pad's bit");
}

/* A set of lines on each side of the first 32, as quiescence keeps it on. */
static void
test_lines(void)
{
	static const uint32_t on[] = { 3, 14, 35, 36, 37 };
	const smlm_core_lines_t kept = SMLM_CORE_LINE_SET(3) |
	    SMLM_CORE_LINE_SET(36) | SMLM_CORE_LINE_SET(37);

	__asm__ volatile ("cpsid i");
	for (uint32_t i = 0; i < sizeof(on) / sizeof(on[0]); i++)
		smlm_core_line_on(on[i]);
	must(!smlm_core_lines_are_off_but(kept), "a line that is on");
	smlm_core_lines_off_but(kept);
	for (uint32_t line = 0; line < SMLM_CORE_LINES; line++)
		must(smlm_core_line_is_on(line) == ((kept >> line & 1) != 0),
		    "the lines kept on");
	must(smlm_core_lines_are_off_but(kept) &&
	    !smlm_core_lines_are_off_but(SMLM_CORE_LINE_SET(3)) &&
	    !smlm_core_lines_are_off_but(kept & ~SMLM_CORE_LINE_SET(37)),
	    "the lines that are on");
	smlm_core_line_pend(37);
	must(smlm_core_lines_pend(SMLM_CORE_LINE_SET(37)) &&
	    !smlm_core_lines_pend(SMLM_CORE_LINE_SET(5)), "a pending line");
}

[[noreturn]] void
smlm_qualify_reset(void)
{
	test_lines();
	test_arming();
	test_pwm_counters();
	test_pwm_outputs();
	test_converter();
	test_pads();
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
