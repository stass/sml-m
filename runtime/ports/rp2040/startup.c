/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Reset and exception entry of the port's firmware, over the chip's part
 * (chip_start.h) and the core's (core.h).  What the boot ROM asks for at the
 * firmware's start in flash is the chip's; reset is entered through the vector
 * table.  Startup runs in three phases, each using only what exists when it runs:
 *
 * 1. From flash, with the stack and no static storage but the chip's record
 *    of its starts (start_record.h): the watchdog rule.
 *    The reason register and scratch register 4 are read, the mark written
 *    there and the watchdog armed with its longest timeout and a reset that
 *    leaves the oscillators running.  A watchdog reset that found the mark
 *    enters BOOTSEL through the boot ROM, once what the ROM's reboot waits
 *    for is there.  Every reboot path of the boot ROM, PICOBOOT
 *    and pico-sdk writes scratch register 4, and a RUN-pin or power reset
 *    clears it, so the mark survives only a reset that no reboot set up: a
 *    hang, a lockup or a fault after the arming.
 * 2. Still from flash: the firmware's code and initialized data copied to
 *    SRAM and its zero-initialized data cleared.
 * 3. Over the copied data, the first phase that calls pico-sdk or reads static
 *    storage: the core's modes, the chip's clocks, the tick of 1 us from the
 *    crystal, the timer and the other blocks reset, the pads at rest, and the
 *    priorities of the lines.
 *
 * The main stack takes the lowest addresses of SRAM and grows down toward
 * its start, where the core's guard stands, for HardFault too, so the first
 * push past the stack faults before it writes; a core with a register for it has
 * the guard from the first act on, another at the end of phase 3.  Every fault
 * enters HardFault, which forces a watchdog reset and touches nothing else; a
 * fault whose entry cannot push its frame locks the core up, which the watchdog
 * ends.  Either way the mark is in place and the next start enters BOOTSEL.
 */

#include <stddef.h>
#include <stdint.h>

#include "hardware/resets.h"
#include "hardware/structs/watchdog.h"

#include "chip_registers.h"
#include "chip_start.h"
#include "core.h"
#include "rp2040.h"
#include "start_record.h"
#include "timer.h"

/*
 * The mark in scratch register 4.  No reboot path writes it: they write
 * zero or the boot ROM's watchdog-boot magic number there.
 */
#define MARK	0x534d4c4du	/* "SMLM" */

/* Code that runs before the copy, phases 1 and 2, and the HardFault handler. */
#define BOOT	SMLM_CHIP_BOOT

/* The linker script's symbols. */
extern uint32_t smlm_rp2040_stack_limit[];
extern uint32_t smlm_rp2040_stack_top[];
extern uint32_t smlm_rp2040_sram_load[];
extern uint32_t smlm_rp2040_sram_start[];
extern uint32_t smlm_rp2040_sram_end[];
extern uint32_t smlm_rp2040_bss_start[];
extern uint32_t smlm_rp2040_bss_end[];

void	smlm_rp2040_reset(void);
[[noreturn, gnu::noinline]] static void	phase_three(uint32_t reason);

/*
 * The vector table, at the image's start in flash: the core's exceptions,
 * with forcing the reset for every fault and PendSV for tests that run code
 * in a handler, and then the chip's lines, whose handlers are all weak below.
 */
[[gnu::section(".vectors"), gnu::used]]
static const smlm_core_vector_t
    smlm_rp2040_vectors[SMLM_CORE_EXCEPTIONS + SMLM_CORE_LINES] = {
	SMLM_CORE_EXCEPTION_VECTORS(smlm_rp2040_stack_top, smlm_rp2040_reset,
	    smlm_rp2040_pendsv, SMLM_CHIP_FAULT_ENTRY),
	SMLM_CHIP_LINE_VECTORS(smlm_rp2040_force_reset),
};

#ifdef SMLM_RP2040_SEED_RESET_IN_SRAM
/* The seed: reset linked with the code that phase 2 has not copied yet. */
[[noreturn]] void
#else
[[BOOT, noreturn]] void
#endif
smlm_rp2040_reset(void)
{
	const uint32_t *from = smlm_rp2040_sram_load;
	uint32_t reason;
	bool marked;

	/* The core's first act, which touches nothing that could hang. */
	smlm_core_begin(smlm_rp2040_stack_limit, smlm_rp2040_vectors);

	/*
	 * Phase 1: the watchdog rule, before anything that could hang but what
	 * the arming itself waits for.
	 */
	reason = watchdog_hw->reason;
	marked = watchdog_hw->scratch[4] == MARK;
	smlm_chip_arm_watchdog(MARK);
#ifdef SMLM_RP2040_SEED_BOOT_CALL
	/* The seed: a call from phase 1 into code that is not in SRAM yet. */
	(void)clock_get_hz(clk_sys);
#endif
#ifdef SMLM_RP2040_SEED_EARLY_HANG
	/*
	 * The seed: on a start the mark did not send to BOOTSEL, a hang
	 * before the chip is ready for the decision.
	 */
	if (!(reason != 0 && marked))
		for (;;)
			;
#endif
	smlm_chip_before_decision();
	if (reason != 0 && marked)
		smlm_chip_enter_loader(reason);

	/*
	 * A reset of the core alone left the DMA at its work, which would read
	 * and write what follows; it leaves reset in phase 3.
	 */
	hw_set_bits(&resets_hw->reset, RESETS_RESET_DMA_BITS);

	/*
	 * Phase 2: code and initialized data to SRAM, zero-initialized data
	 * cleared.  The stores are volatile so that the compiler makes no call
	 * of a memory function, whose code is not in SRAM yet.
	 */
	for (volatile uint32_t *to = smlm_rp2040_sram_start;
	    to < smlm_rp2040_sram_end; )
		*to++ = *from++;
	for (volatile uint32_t *to = smlm_rp2040_bss_start;
	    to < smlm_rp2040_bss_end; )
		*to++ = 0;
	phase_three(reason);
}

/*
 * Forces the watchdog's reset at once, after what the chip needs before it, and
 * touches nothing else: the mark stays, so the next start enters BOOTSEL.  In flash, so that it serves a
 * fault in phase 1 too.
 */
[[BOOT, noreturn]] void
smlm_rp2040_force_reset(void)
{
	smlm_chip_before_reset();
	hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
	for (;;)
		;
}

/* PendSV, unless the firmware runs something there: a stray exception. */
[[gnu::weak]] void
smlm_rp2040_pendsv(void)
{
	smlm_rp2040_force_reset();
}

/* The USB controller's interrupt in a firmware with no console. */
[[gnu::weak]] void
smlm_rp2040_usb(void)
{
	smlm_rp2040_force_reset();
}

/* The wrap of a PWM slice in a firmware with no PWM output. */
[[gnu::weak]] void
smlm_rp2040_pwm_irq(void)
{
	smlm_rp2040_force_reset();
}

/* A level that an input pin was asked for, in a firmware with no input. */
[[gnu::weak]] void
smlm_rp2040_input_irq(void)
{
	smlm_rp2040_force_reset();
}

/* The engine's alarm in a firmware with no engine. */
[[gnu::weak]] void
smlm_rp2040_alarm_irq(void)
{
	smlm_rp2040_force_reset();
}

/* The ends of the color LEDs' frames in a firmware with no generator. */
[[gnu::weak]] void
smlm_rp2040_generator_0(void)
{
	smlm_rp2040_force_reset();
}

[[gnu::weak]] void
smlm_rp2040_generator_1(void)
{
	smlm_rp2040_force_reset();
}

/* The third alarm in a firmware with no test device. */
[[gnu::weak]] void
smlm_rp2040_device_irq(void)
{
	smlm_rp2040_force_reset();
}

void
smlm_rp2040_set_priority(uint32_t irq, uint32_t priority)
{
	smlm_core_set_line_priority(irq, priority);
}

/* Phase 3, after the copy: all that calls pico-sdk or reads statics. */
[[noreturn, gnu::noinline]] static void
phase_three(uint32_t reason)
{
	uint32_t early_left = watchdog_hw->ctrl & WATCHDOG_CTRL_TIME_BITS;

	smlm_core_prepare();
	smlm_chip_start_clocks();
	watchdog_hw->load = SMLM_CHIP_WATCHDOG_LIMIT;
	reset_block(SMLM_CHIP_PERIPHERALS);
	unreset_block_wait(SMLM_CHIP_PERIPHERALS);
	smlm_chip_see_counter();
	smlm_chip_rest_pads();
	smlm_core_set_four_priorities(SMLM_CHIP_TIMER_LINE,
	    SMLM_RP2040_ALARM_PRIORITIES);
	smlm_rp2040_set_priority(SMLM_CHIP_PWM_LINE, SMLM_RP2040_PWM_PRIORITY);
	smlm_rp2040_set_priority(PIO0_IRQ_0, SMLM_RP2040_LOWEST_PRIORITY);
	smlm_rp2040_set_priority(PIO0_IRQ_1, SMLM_RP2040_LOWEST_PRIORITY);
	smlm_rp2040_set_priority(IO_IRQ_BANK0, SMLM_RP2040_LOWEST_PRIORITY);
	smlm_core_start_guard(SRAM_BASE);
	smlm_chip_record_start(reason, early_left);

	smlm_rp2040_main();
	for (;;)
		smlm_rp2040_feed();
}

uint64_t
smlm_rp2040_now_us(void)
{
	uint32_t high, low;

	do {
		high = SMLM_CHIP_TIMER->timerawh;
		low = SMLM_CHIP_TIMER->timerawl;
	} while (high != SMLM_CHIP_TIMER->timerawh);
	return (uint64_t)high << 32 | low;
}

void
smlm_rp2040_feed(void)
{
	const uint64_t now = smlm_rp2040_now_us();

	if (now < smlm_rp2040_run_deadline_us && smlm_chip_feeds(now))
		watchdog_hw->load = SMLM_CHIP_WATCHDOG_LIMIT;
}

void
smlm_rp2040_progress(uint32_t mark)
{
	smlm_chip_record_progress(mark);
}
