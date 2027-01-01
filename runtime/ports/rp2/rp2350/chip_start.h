/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The RP2350's part of startup (startup.c), which alone includes this
 * (../rp2040/chip_start.h has the same names): the arming of the watchdog,
 * the way into the boot ROM's loader, the clocks, the pads' rest state, and
 * the handlers' places in the vector table.  What the first phase calls lies
 * in flash and reads no static storage.
 */

#ifndef SMLM_CHIP_START_H
#define SMLM_CHIP_START_H

#include <stdint.h>

#include "boot/picoboot_constants.h"
#include "hardware/clocks.h"
#include "hardware/pll.h"
#include "hardware/resets.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/powman.h"
#include "hardware/structs/psm.h"
#include "hardware/structs/syscfg.h"
#include "hardware/structs/ticks.h"
#include "hardware/structs/watchdog.h"
#include "hardware/structs/xosc.h"

#include "chip_registers.h"
#include "core.h"
#include "panel_lines.h"
#include "rp2.h"
#include "start_record.h"
#include "timer.h"

/* Code that runs from flash, before the copy to SRAM. */
#define SMLM_CHIP_BOOT	gnu::section(".boot"), gnu::noinline

/* The two-letter code of the boot ROM's reboot, by which its lookup finds it. */
#define ROM_REBOOT		((uint32_t)'R' | (uint32_t)'B' << 8)

/* The shortest wait of the ROM's reboot: with none it does not restart. */
#define ROM_REBOOT_DELAY_MS	1u

/* The watchdog's limit in its ticks of 1 us: about 8.4 s, as on the RP2040. */
#define SMLM_CHIP_WATCHDOG_LIMIT	0x800000u

/*
 * A tick of 1 us from the 12 MHz crystal.  Until phase 3 moves clk_ref to the
 * crystal the count divides the clock that the boot ROM left, whose rate no
 * datasheet figure states.
 */
#define TICK_CYCLES	(XOSC_HZ / 1000000u)

/* The power manager's switch to its own slow clock; the header has no name. */
#define SLOW_POWMAN_CLOCK	(1u << 0)

/*
 * What phase 3 takes into reset and out again: the timer; the user GPIOs and
 * their pads; the PWM block and the converter, which run nothing then; the
 * DMA; the programmable I/O blocks, of the color LEDs' generators, of a panel
 * and of timed pulses; and the random number generator.  A firmware of a board with a panel holds the panel dark from its
 * first phase on, and leaves the pads and their bank as they are.
 */
#ifndef SMLM_RP2350_PANEL
#define PAD_BLOCKS	(RESETS_RESET_IO_BANK0_BITS |			\
	RESETS_RESET_PADS_BANK0_BITS)
#else
#define PAD_BLOCKS	0u
#endif
#define SMLM_CHIP_PERIPHERALS	(RESETS_RESET_TIMER0_BITS |		\
	RESETS_RESET_DMA_BITS | RESETS_RESET_PIO0_BITS |		\
	RESETS_RESET_PIO1_BITS | RESETS_RESET_PIO2_BITS |		\
	RESETS_RESET_PWM_BITS |						\
	RESETS_RESET_ADC_BITS | RESETS_RESET_TRNG_BITS | PAD_BLOCKS)

/*
 * The lines' entries of the vector table, from line 0 on, with other for each
 * that nothing enables.  The timer's first and third alarms are the engine's
 * and a test device's, the PWM block's interrupt the PWM outputs', the USB
 * controller's the console's, the first programmable I/O block's two the ends
 * of the color LEDs' frames, the DMA's first a panel's where there is one,
 * the GPIO bank's the input pins', the two UARTs' the serial lines', the two I2C
 * controllers' the I2C bus's, the fourth alarm these drivers', and the DMA's second line
 * the SPI bus's, and the third programmable I/O block's first that of timed pulses.  The
 * second alarm ends the idle's sleep, where its handler never runs.
 */
#ifdef SMLM_RP2350_PANEL
#define PANEL_VECTOR(other)	smlm_rp2350_panel
#else
#define PANEL_VECTOR(other)	(other)
#endif
#define SMLM_CHIP_LINE_VECTORS(other)					\
	smlm_rp2_alarm_irq, (other), smlm_rp2_device_irq,	/* 0 to 2 */ \
	smlm_rp2_shared_irq,					/* 3 */	\
	(other), (other), (other), (other),			/* 4 to 7 */ \
	smlm_rp2_pwm_irq,					/* 8 */	\
	(other), PANEL_VECTOR(other), smlm_rp2_spi_irq,		/* 9 to 11 */ \
	(other), (other),					/* 12, 13 */ \
		smlm_rp2_usb,					/* 14 */ \
		smlm_rp2_generator_0, smlm_rp2_generator_1,	/* 15, 16 */ \
	(other), (other), smlm_rp2_recorder_irq, (other),	/* 17 to 20 */ \
	smlm_rp2_input_irq,					/* 21 */ \
	(other), (other), (other), (other), (other), (other),	/* 22 to 27 */ \
	(other), (other), (other), (other), (other),		/* 28 to 32 */ \
	smlm_rp2_uart_0, smlm_rp2_uart_1, (other),		/* 33 to 35 */ \
		smlm_rp2_i2c_irq, smlm_rp2_i2c_irq,		/* 36, 37 */ \
	(other), (other),					/* 38, 39 */ \
	(other), (other), (other), (other), (other), (other),	/* 40 to 45 */ \
	(other), (other), (other), (other), (other), (other)	/* 46 to 51 */
static_assert(TIMER0_IRQ_0 + SMLM_RP2_ALARM_ENGINE == 0 &&
    TIMER0_IRQ_0 + SMLM_RP2_ALARM_DEVICE == 2 && PWM_IRQ_WRAP_0 == 8 &&
    DMA_IRQ_0 == 10 && DMA_IRQ_1 == 11 && USBCTRL_IRQ == 14 &&
    PIO0_IRQ_0 == 15 && PIO0_IRQ_1 == 16 &&
    SMLM_CHIP_RECORDER_LINE == 19 &&
    IO_IRQ_BANK0 == 21 && NUM_IRQS == 52 &&
    TIMER0_IRQ_0 + SMLM_RP2_ALARM_SHARED == 3 && UART0_IRQ == 33 && I2C0_IRQ == 36 &&
    UART1_IRQ == 34 && I2C1_IRQ == 37,
    "the handlers' places in the table");

/* The panel's DMA, and a feed, in a firmware that has no panel for programs. */
#ifdef SMLM_RP2350_PANEL
[[gnu::weak]] bool
smlm_rp2350_panel_feeds([[maybe_unused]] uint64_t now)
{
	return (true);
}

[[gnu::weak]] void
smlm_rp2350_panel(void)
{
	smlm_rp2_force_reset();
}
#endif

uint32_t smlm_rp2350_reset_reason;

/*
 * A fault's entry: the forced reset, unless a test firmware links the record
 * of a fault, which its handler of this name writes.
 */
#define SMLM_CHIP_FAULT_ENTRY	smlm_hard_fault
void	smlm_hard_fault(void);

[[SMLM_CHIP_BOOT, gnu::weak]] void
smlm_hard_fault(void)
{
	smlm_rp2_force_reset();
}

/* A tick generator, from its start. */
[[gnu::always_inline]] static inline void
start_tick(uint32_t tick)
{
	ticks_hw->ticks[tick].ctrl = 0;
	ticks_hw->ticks[tick].cycles = TICK_CYCLES;
	ticks_hw->ticks[tick].ctrl = TICKS_WATCHDOG_CTRL_ENABLE_BITS;
}

/*
 * Arms the watchdog with a reset that leaves both oscillators running, and
 * with them the core's debug and choice of cores, and leaves the mark in
 * scratch register 4.  The reset takes the clock generators with it, and the
 * power manager may be running from clk_ref; so the power manager goes to its
 * own clock first, by the switch in the block SYSCFG, which the watchdog's
 * reset clears only as it resets the clocks.  Then the watchdog's tick,
 * without which it does not count.  Every write is a plain one: a test follows
 * their order.
 *
 * The wait for SYSCFG is the one loop of a start that no watchdog bounds.  The
 * block is clocked by clk_sys, on which this code runs.
 */
[[gnu::always_inline]] static inline void
smlm_chip_arm_watchdog(uint32_t mark)
{
	watchdog_hw->ctrl = 0;
#ifdef SMLM_RP2350_SEED_POWMAN_LATE
	/* The seed: armed while the power manager may run from clk_ref. */
	watchdog_hw->ctrl = WATCHDOG_CTRL_ENABLE_BITS;
#endif
	resets_hw->reset = resets_hw->reset & ~RESETS_RESET_SYSCFG_BITS;
	while ((resets_hw->reset_done & RESETS_RESET_SYSCFG_BITS) == 0)
		;
	syscfg_hw->auxctrl = SLOW_POWMAN_CLOCK;
	start_tick(TICK_WATCHDOG);
	psm_hw->wdsel = PSM_WDSEL_BITS & ~(PSM_WDSEL_ROSC_BITS |
	    PSM_WDSEL_XOSC_BITS | PSM_WDSEL_PROC_COLD_BITS);
	watchdog_hw->scratch[4] = mark;
	watchdog_hw->load = SMLM_CHIP_WATCHDOG_LIMIT;
	watchdog_hw->ctrl = WATCHDOG_CTRL_ENABLE_BITS;
}

/*
 * The call into the boot ROM's reboot into its loader: both of its interfaces
 * enabled, no activity LED.  The ROM reboots through the watchdog, starts the
 * watchdog's tick itself and writes scratch register 4, so the mark is gone
 * before the loader runs.
 */
[[SMLM_CHIP_BOOT, noreturn]] static void
enter_bootsel(void)
{
	typedef void *(*lookup_t)(uint32_t code, uint32_t mask);
	typedef int (*reboot_t)(uint32_t flags, uint32_t delay_ms,
	    uint32_t loader_flags, uint32_t light);
	lookup_t lookup =
	    (lookup_t)(uintptr_t)*(const uint16_t *)SMLM_CORE_ROM_LOOKUP;
	reboot_t reboot = (reboot_t)lookup(ROM_REBOOT, SMLM_CORE_ROM_CALLER);

	(void)reboot(REBOOT2_FLAG_REBOOT_TYPE_BOOTSEL |
	    REBOOT2_FLAG_NO_RETURN_ON_SUCCESS, ROM_REBOOT_DELAY_MS, 0, 0);
	for (;;)
		;
}

[[gnu::always_inline, noreturn]] static inline void
smlm_chip_enter_loader([[maybe_unused]] uint32_t reason)
{
	enter_bootsel();
}

/* Takes the user pads' blocks out of reset.  The wait ends, since nothing holds them there. */
[[gnu::always_inline]] static inline void
open_pads(void)
{
	const uint32_t blocks = RESETS_RESET_IO_BANK0_BITS |
	    RESETS_RESET_PADS_BANK0_BITS;

	hw_clear_bits(&resets_hw->reset, blocks);
	while (~resets_hw->reset_done & blocks)
		;
}

/*
 * Every pad at rest and connected, but for a panel's enable line, which holds the
 * panel dark and would light it at rest.  A reset by the watchdog or the ROM leaves
 * the latches that isolate a pad as they were, so a pad may hold until here what an
 * earlier firmware made it.  A turn of the loop for each pad, so that the registers are
 * enough in a fault, which may have left no stack.
 */
[[gnu::always_inline]] static inline void
smlm_chip_rest_pads(void)
{
#pragma clang loop unroll(disable)
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++) {
#ifdef SMLM_RP2350_PANEL
		if (pad == SMLM_PANEL_DARK)
			continue;
#endif
		smlm_chip_leave_pad(pad);
		smlm_chip_connect_pad(pad,
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0);
	}
}

/*
 * Before a reset that the firmware makes: a pad may keep what it was through the reset
 * and for as long as the chip stays in its loader, with a motor or a light behind it.
 * So every pad is brought to rest and a panel is dark, and no handler runs any more
 * that would drive one again.
 */
[[gnu::always_inline]] static inline void
smlm_chip_before_reset(void)
{
#ifndef SMLM_RP2_SEED_HANDLER_BEHIND_REST
	smlm_core_mask();
#endif
	open_pads();
#ifdef SMLM_RP2350_PANEL
	smlm_panel_hold_dark();
#endif
#ifndef SMLM_RP2_SEED_PADS_LEFT
	smlm_chip_rest_pads();
#endif
}

/* Whether the watchdog is fed at now, which a board with a panel decides. */
[[gnu::always_inline]] static inline bool
smlm_chip_feeds([[maybe_unused]] uint64_t now)
{
#ifdef SMLM_RP2350_PANEL
	return (smlm_rp2350_panel_feeds(now));
#else
	return (true);
#endif
}

/*
 * What the watchdog rule needs before its decision: nothing on this chip,
 * whose ROM waits for no crystal.  A firmware of a board with a panel turns the
 * panel dark here, so that it is dark in a start that ends in the loader too:
 * there the pads are no firmware's, but the panel has no lit row to show.  The
 * wait is for blocks that nothing holds in reset.
 */
[[SMLM_CHIP_BOOT]] static void
smlm_chip_before_decision(void)
{
#ifdef SMLM_RP2350_PANEL
	open_pads();
	smlm_panel_hold_dark();
	smlm_panel_latch_row(SMLM_PANEL_NO_COLUMN);
#endif
}

/*
 * The clocks of pico-sdk's default: clk_ref from the 12 MHz crystal, the
 * system PLL at 1500 MHz divided by five and two for clk_sys at 150 MHz, the
 * USB PLL at 48 MHz for clk_usb and clk_adc, and clk_peri from clk_sys.  The
 * core's voltage stays as the regulator starts.  First the crystal, with the
 * board's longer start-up delay, or kept running when a reset left it so; the
 * armed watchdog bounds the wait.  The glitchless clocks go back to their
 * reset sources before the PLLs they may run from are reset.  Every clock
 * goes on while the cores sleep: the timer and the watchdog end a sleep.
 * Last, the ticks of the watchdog and the timer, 1 us from the crystal.
 *
 * Each block that phase 3 takes out of reset has its clock by then: without its
 * clock the converter never says that its reset is over.
 */
static void
smlm_chip_start_clocks(void)
{
	/* An ENABLE field of zero is no valid code: only the range is set. */
	xosc_hw->ctrl = XOSC_CTRL_FREQ_RANGE_VALUE_1_15MHZ;
	xosc_hw->startup = (XOSC_HZ / 1000u + 128u) / 256u *
	    PICO_XOSC_STARTUP_DELAY_MULTIPLIER;
	xosc_hw->ctrl = XOSC_CTRL_FREQ_RANGE_VALUE_1_15MHZ |
	    XOSC_CTRL_ENABLE_VALUE_ENABLE << XOSC_CTRL_ENABLE_LSB;
	while ((xosc_hw->status & XOSC_STATUS_STABLE_BITS) == 0)
		;

	clocks_hw->resus.ctrl = 0;
	hw_clear_bits(&clocks_hw->clk[clk_sys].ctrl,
	    CLOCKS_CLK_SYS_CTRL_SRC_BITS);
	while (clocks_hw->clk[clk_sys].selected != 1)
		;
	hw_clear_bits(&clocks_hw->clk[clk_ref].ctrl,
	    CLOCKS_CLK_REF_CTRL_SRC_BITS);
	while (clocks_hw->clk[clk_ref].selected != 1)
		;
	pll_init(pll_sys, PLL_SYS_REFDIV, PLL_SYS_VCO_FREQ_HZ,
	    PLL_SYS_POSTDIV1, PLL_SYS_POSTDIV2);
#ifdef SMLM_RP2_SEED_CLOCKS_HANG
	/* The seed: a hang while the clocks are set up. */
	for (;;)
		;
#endif
	pll_init(pll_usb, PLL_USB_REFDIV, PLL_USB_VCO_FREQ_HZ,
	    PLL_USB_POSTDIV1, PLL_USB_POSTDIV2);
	clock_configure_undivided(clk_ref,
	    CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC, 0, XOSC_HZ);
	clock_configure_undivided(clk_sys,
	    CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLKSRC_CLK_SYS_AUX,
	    CLOCKS_CLK_SYS_CTRL_AUXSRC_VALUE_CLKSRC_PLL_SYS, SYS_CLK_HZ);
	clock_configure_undivided(clk_usb, 0,
	    CLOCKS_CLK_USB_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB, USB_CLK_HZ);
	clock_configure_undivided(clk_adc, 0,
	    CLOCKS_CLK_ADC_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB, USB_CLK_HZ);
	clock_configure_undivided(clk_peri, 0,
	    CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS, SYS_CLK_HZ);
	clocks_hw->sleep_en0 = CLOCKS_SLEEP_EN0_BITS;
	clocks_hw->sleep_en1 = CLOCKS_SLEEP_EN1_BITS;
	start_tick(TICK_WATCHDOG);
	start_tick(TICK_TIMER0);
}
static_assert(SYS_CLK_HZ == 150000000, "the clock of the system");

/*
 * Waits until the microsecond counter moves, which has a tick of its own: a
 * counter that stands would have the firmware feed the watchdog for ever,
 * since a run deadline would never come.  Nothing feeds it here.
 */
static void
smlm_chip_see_counter(void)
{
	uint64_t from;

#ifdef SMLM_RP2350_SEED_NO_COUNTER
	/* The seed: the counter stands. */
	SMLM_CHIP_TIMER->pause = TIMER_PAUSE_BITS;
#endif
	from = smlm_rp2_now_us();
	while (smlm_rp2_now_us() == from)
		;
}

/* Keeps the reasons of the reset for the firmware. */
static inline void
smlm_chip_record_start(uint32_t reason, [[maybe_unused]] uint32_t early_left)
{
	const uint32_t causes = powman_hw->chip_reset &
	    ~(POWMAN_CHIP_RESET_RESCUE_FLAG_BITS |
	    POWMAN_CHIP_RESET_DOUBLE_TAP_BITS);

	smlm_rp2350_reset_reason = causes | reason;
}
static_assert((POWMAN_CHIP_RESET_BITS & 0xffffu &
    ~(POWMAN_CHIP_RESET_RESCUE_FLAG_BITS |
    POWMAN_CHIP_RESET_DOUBLE_TAP_BITS)) == 0 && WATCHDOG_REASON_BITS == 3,
    "one word holds both registers");

#endif
