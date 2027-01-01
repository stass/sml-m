/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Reset and exception entry of the port's firmware, over the chip's part
 * (chip_start.h) and the core's (core.h).  What the boot ROM asks for at the
 * firmware's start in flash is the chip's.  An Arm core enters reset through the
 * vector table, and a RISC-V core by the core's own code, the image's first bytes,
 * which then calls it.  Startup runs in three phases, each using only what exists
 * when it runs:
 *
 * 1. From flash, with the stack and no static storage but the chip's record
 *    of its starts (start_record.h): the watchdog rule.
 *    The reason register and scratch register 4 are read, the mark written
 *    there and the watchdog armed with its longest timeout and a reset that
 *    leaves the oscillators running.  A watchdog reset that found the mark
 *    enters BOOTSEL through the boot ROM, once what the ROM's reboot waits
 *    for is there and the chip's pads may meet a reset.  Every reboot path of the boot ROM, PICOBOOT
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
 * its start, where the core's guard stands, for an Arm core's HardFault too, so the
 * first push past the stack faults before it writes; a core with a register for it
 * has the guard from the first act on, another at the end of phase 3.  Every fault
 * ends in a forced watchdog reset, behind what the chip needs first: an Arm core enters
 * HardFault, a Cortex-M33 with no room for the frame too, where a Cortex-M0+ locks up,
 * which the watchdog ends; a RISC-V core's entry uses no stack.  Either way the mark is
 * in place and the next start enters BOOTSEL.
 */

#include <stddef.h>
#include <stdint.h>

#include "hardware/resets.h"
#include "hardware/structs/watchdog.h"

#include "chip_registers.h"
#include "chip_start.h"
#include "core.h"
#include "rp2.h"
#include "start_record.h"
#include "timer.h"
#include "unit_turn.h"

/*
 * The mark in scratch register 4.  No reboot path writes it: they write
 * zero or the boot ROM's watchdog-boot magic number there.
 */
#define MARK	0x534d4c4du	/* "SMLM" */

/* Code that runs before the copy, phases 1 and 2, and the HardFault handler. */
#define BOOT	SMLM_CHIP_BOOT

/* The linker script's symbols. */
extern uint32_t smlm_rp2_stack_limit[];
extern uint32_t smlm_rp2_stack_top[];
extern uint32_t smlm_rp2_sram_load[];
extern uint32_t smlm_rp2_sram_start[];
extern uint32_t smlm_rp2_sram_end[];
extern uint32_t smlm_rp2_bss_start[];
extern uint32_t smlm_rp2_bss_end[];

extern const smlm_core_vector_t
    smlm_rp2_vectors[SMLM_CORE_EXCEPTIONS + SMLM_CORE_LINES];
void	smlm_rp2_reset(void);
[[noreturn, gnu::noinline]] static void	phase_three(uint32_t reason);

/*
 * The vector table: the core's exceptions, where it takes them from this table,
 * with forcing the reset for every fault and PendSV for tests that run code
 * in a handler, and then the chip's lines, whose handlers are all weak below.
 */
[[SMLM_CORE_VECTORS]] const smlm_core_vector_t
    smlm_rp2_vectors[SMLM_CORE_EXCEPTIONS + SMLM_CORE_LINES] = {
	SMLM_CORE_EXCEPTION_VECTORS(smlm_rp2_stack_top, smlm_rp2_reset,
	    smlm_rp2_pendsv, SMLM_CHIP_FAULT_ENTRY)
	SMLM_CHIP_LINE_VECTORS(smlm_rp2_force_reset),
};

/*
 * Resets into the boot ROM's loader, from a start that a hang or a fault led to.  This
 * and smlm_rp2_force_reset are the two ways in which the firmware makes a reset, each
 * behind what the chip needs first.
 */
[[gnu::always_inline, noreturn]] static inline void
reset_into_loader(uint32_t reason)
{
	smlm_chip_before_reset();
	smlm_chip_enter_loader(reason);
}

#ifdef SMLM_RP2_SEED_RESET_IN_SRAM
/* The seed: reset linked with the code that phase 2 has not copied yet. */
[[noreturn]] void
#else
[[BOOT, noreturn]] void
#endif
smlm_rp2_reset(void)
{
	const uint32_t *from = smlm_rp2_sram_load;
	uint32_t reason;
	bool marked;

	/* The core's first act, which touches nothing that could hang. */
	smlm_core_begin(smlm_rp2_stack_limit, smlm_rp2_vectors);

	/*
	 * Phase 1: the watchdog rule, before anything that could hang but what
	 * the arming itself waits for.
	 */
	reason = watchdog_hw->reason;
	marked = watchdog_hw->scratch[4] == MARK;
	smlm_chip_arm_watchdog(MARK);
#ifdef SMLM_RP2_SEED_BOOT_CALL
	/* The seed: a call from phase 1 into code that is not in SRAM yet. */
	(void)clock_get_hz(clk_sys);
#endif
#ifdef SMLM_RP2_SEED_EARLY_HANG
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
		reset_into_loader(reason);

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
	for (volatile uint32_t *to = smlm_rp2_sram_start;
	    to < smlm_rp2_sram_end; )
		*to++ = *from++;
	for (volatile uint32_t *to = smlm_rp2_bss_start;
	    to < smlm_rp2_bss_end; )
		*to++ = 0;
	smlm_core_see_copied_code();
	phase_three(reason);
}

/*
 * Forces the watchdog's reset at once, behind what the chip needs before it, and
 * touches nothing else: the mark stays, so the next start enters BOOTSEL.  In flash,
 * so that it serves a fault in phase 1 too, and with no use of the stack, of which a
 * fault may have left none: the link check holds it to that.
 */
[[BOOT, noreturn]] void
smlm_rp2_force_reset(void)
{
#ifdef SMLM_RP2_SEED_RESET_ON_STACK
	/* The seed: a word on the stack. */
	volatile uint32_t word = 0;

	(void)word;
#endif
	smlm_chip_before_reset();
	hw_set_bits(&watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);
	for (;;)
		;
}

/* PendSV, unless the firmware runs something there: a stray exception. */
[[gnu::weak]] void
smlm_rp2_pendsv(void)
{
	smlm_rp2_force_reset();
}

/* The USB controller's interrupt in a firmware with no console. */
[[gnu::weak]] void
smlm_rp2_usb(void)
{
	smlm_rp2_force_reset();
}

/* The wrap of a PWM slice in a firmware with no PWM output. */
[[gnu::weak]] void
smlm_rp2_pwm_irq(void)
{
	smlm_rp2_force_reset();
}

/* An edge that an input pin was asked for, in a firmware with no input. */
[[gnu::weak]] void
smlm_rp2_input_irq(void)
{
	smlm_rp2_force_reset();
}

/* The alarm that the drivers share, in a firmware with no engine. */
[[gnu::weak, gnu::alias("smlm_rp2_force_reset")]] void	smlm_rp2_shared_irq(void);

/* The I2C bus's controllers, in a firmware with no bus. */
[[gnu::weak]] void
smlm_rp2_i2c_irq(void)
{
	smlm_rp2_force_reset();
}

/* The UARTs, in a firmware with no serial line. */
[[gnu::weak, gnu::alias("smlm_rp2_force_reset")]] void	smlm_rp2_uart_0(void);
[[gnu::weak, gnu::alias("smlm_rp2_force_reset")]] void	smlm_rp2_uart_1(void);

/* The SPI bus's DMA, in a firmware with no such bus. */
[[gnu::weak, gnu::alias("smlm_rp2_force_reset")]] void	smlm_rp2_spi_irq(void);

/* The engine's alarm in a firmware with no engine. */
[[gnu::weak]] void
smlm_rp2_alarm_irq(void)
{
	smlm_rp2_force_reset();
}

/* The ends of the color LEDs' frames in a firmware with no generator. */
[[gnu::weak]] void
smlm_rp2_generator_0(void)
{
	smlm_rp2_force_reset();
}

[[gnu::weak]] void
smlm_rp2_generator_1(void)
{
	smlm_rp2_force_reset();
}

/* The end of a turn of timed pulses in a firmware with no recorder. */
[[gnu::weak, gnu::alias("smlm_rp2_force_reset")]] void	smlm_rp2_recorder_irq(void);

/* The third alarm in a firmware with no test device. */
[[gnu::weak]] void
smlm_rp2_device_irq(void)
{
	smlm_rp2_force_reset();
}

/* What the engine's end asks of a panel, in a firmware with none. */
[[gnu::weak]] void
smlm_rp2_panel_stop(void)
{
}

[[gnu::weak]] bool
smlm_rp2_panel_rests(void)
{
	return (true);
}

/* Phase 3, after the copy: all that calls pico-sdk or reads statics. */
[[noreturn, gnu::noinline]] static void
phase_three(uint32_t reason)
{
	uint32_t early_left = watchdog_hw->ctrl & WATCHDOG_CTRL_TIME_BITS;

	smlm_core_prepare();
	smlm_chip_start_clocks();
#ifdef SMLM_RP2_LOOK_AT_PADS
	/* A test firmware looks at the pads as the start found them. */
	smlm_rp2_look_at_pads();
#endif
	watchdog_hw->load = SMLM_CHIP_WATCHDOG_LIMIT;
	reset_block(SMLM_CHIP_PERIPHERALS);
	unreset_block_wait(SMLM_CHIP_PERIPHERALS);
	smlm_chip_see_counter();
	smlm_chip_rest_pads();
	for (uint32_t line = 0; line < SMLM_CORE_LINES; line += 4) {
		uint32_t four;

		__builtin_memcpy(&four, &smlm_rp2_priorities[line], sizeof(four));
		smlm_core_set_four_priorities(line, four);
	}
	smlm_core_start_guard(SRAM_BASE);
	smlm_chip_record_start(reason, early_left);

	smlm_rp2_main();
	for (;;)
		smlm_rp2_feed();
}

uint64_t
smlm_rp2_now_us(void)
{
	uint32_t high, low;

	do {
		high = SMLM_CHIP_TIMER->timerawh;
		low = SMLM_CHIP_TIMER->timerawl;
	} while (high != SMLM_CHIP_TIMER->timerawh);
	return (uint64_t)high << 32 | low;
}

void
smlm_rp2_feed(void)
{
	const uint64_t now = smlm_rp2_now_us();

	if (smlm_rp2_turn_stands())
		smlm_rp2_force_reset();
	if (now < smlm_rp2_run_deadline_us && smlm_chip_feeds(now))
		watchdog_hw->load = SMLM_CHIP_WATCHDOG_LIMIT;
}

void
smlm_rp2_progress(uint32_t mark)
{
	smlm_chip_record_progress(mark);
}
