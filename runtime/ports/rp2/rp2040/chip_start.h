/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The RP2040's part of startup (startup.c), which alone includes this: the
 * arming of the watchdog, the way into the boot ROM's loader, the clocks, and
 * the handlers' places in the vector table.  Each chip that the port runs on has
 * this header under the same names.  What the first phase calls lies in flash
 * and reads no static storage.
 */

#ifndef SMLM_CHIP_START_H
#define SMLM_CHIP_START_H

#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/pll.h"
#include "hardware/resets.h"
#include "hardware/structs/psm.h"
#include "hardware/structs/watchdog.h"
#include "hardware/structs/xosc.h"

#include "chip_registers.h"
#include "rp2.h"
#include "start_record.h"
#include "timer.h"

/* Code that runs from flash, before the copy to SRAM. */
#define SMLM_CHIP_BOOT	gnu::section(".boot"), gnu::noinline

/*
 * The boot ROM's function table: the halfword pointers at its fixed
 * addresses 0x14 (the table) and 0x18 (its lookup function), and the
 * two-letter code of reset_usb_boot, the reboot into BOOTSEL.
 */
#define ROM_FUNC_TABLE		((const uint16_t *)0x14)
#define ROM_TABLE_LOOKUP	((const uint16_t *)0x18)
#define ROM_RESET_USB_BOOT	((uint32_t)'U' | (uint32_t)'B' << 8)

/*
 * The watchdog's limit, about 8.4 s: here the counter's whole width.  The seed's
 * is a quarter of it, which the slowest load of a full slot takes longer than.
 */
#ifdef SMLM_RP2_SEED_SHORT_PERIOD
#define SMLM_CHIP_WATCHDOG_LIMIT	(WATCHDOG_LOAD_BITS / 4)
#else
#define SMLM_CHIP_WATCHDOG_LIMIT	WATCHDOG_LOAD_BITS
#endif

/* Its counter goes down by two in a microsecond. */
static_assert(SMLM_CHIP_FEED_PERIOD_US == WATCHDOG_LOAD_BITS / 2);

/*
 * The tick divides clk_ref by this count: 1 us from the 12 MHz crystal.
 * Until phase 3 moves clk_ref to the crystal it divides the ring
 * oscillator, whose rate no datasheet figure states.
 */
#define TICK_CYCLES	(XOSC_HZ / 1000000u)

/* clk_rtc: 46875 Hz, pico-sdk's default. */
#define RTC_HZ		46875u

/*
 * What phase 3 takes into reset and out again: the timer; the user GPIOs and
 * their pads, which leaves each an input with the pad's own pull-down; the PWM
 * block and the converter, which run nothing then; and the DMA and the
 * programmable I/O blocks, of the color LEDs' generators and of timed pulses.
 */
#define SMLM_CHIP_PERIPHERALS	(RESETS_RESET_TIMER_BITS |		\
	RESETS_RESET_DMA_BITS | RESETS_RESET_PIO0_BITS |		\
	RESETS_RESET_PIO1_BITS |						\
	RESETS_RESET_IO_BANK0_BITS | RESETS_RESET_PADS_BANK0_BITS |	\
	RESETS_RESET_PWM_BITS | RESETS_RESET_ADC_BITS)

/*
 * The lines' entries of the vector table, from line 0 on, with other for each that
 * nothing enables.  The timer's first and third alarms are the engine's and a test
 * device's, the PWM block's interrupt the PWM outputs', the USB controller's the
 * console's, the first programmable I/O block's two the ends of the color LEDs'
 * frames, the second one's first the end of a turn of timed pulses, the GPIO bank's
 * the input pins', the two UARTs' the serial lines', the two I2C controllers' the
 * I2C bus's, the fourth alarm these drivers', and the DMA's second line the SPI bus's.
 * The second alarm ends the idle's sleep, where its handler never runs.
 */
#define SMLM_CHIP_LINE_VECTORS(other)					\
	smlm_rp2_alarm_irq, (other), smlm_rp2_device_irq,	/* 0 to 2 */ \
	smlm_rp2_shared_irq, smlm_rp2_pwm_irq, smlm_rp2_usb, /* 3 to 5 */ \
		(other), smlm_rp2_generator_0,			/* 6, 7 */ \
		smlm_rp2_generator_1,				/* 8 */	\
	smlm_rp2_recorder_irq, (other), (other), smlm_rp2_spi_irq, /* 9 to 12 */ \
		smlm_rp2_input_irq, (other), (other),		/* 13 to 15 */ \
	(other), (other), (other), (other),			/* 16 to 19 */ \
	smlm_rp2_uart_0, smlm_rp2_uart_1, (other), smlm_rp2_i2c_irq, /* 20 to 23 */ \
	smlm_rp2_i2c_irq, (other), (other), (other),		/* 24 to 27 */ \
	(other), (other), (other), (other)			/* 28 to 31 */
static_assert(TIMER_IRQ_0 + SMLM_RP2_ALARM_ENGINE == 0 &&
    TIMER_IRQ_0 + SMLM_RP2_ALARM_DEVICE == 2 && PWM_IRQ_WRAP == 4 &&
    USBCTRL_IRQ == 5 && PIO0_IRQ_0 == 7 && PIO0_IRQ_1 == 8 &&
    PIO1_IRQ_0 == 9 && DMA_IRQ_1 == 12 &&
    IO_IRQ_BANK0 == 13 && TIMER_IRQ_0 + SMLM_RP2_ALARM_SHARED == 3 &&
    UART0_IRQ == 20 && UART1_IRQ == 21 && I2C0_IRQ == 23 && I2C1_IRQ == 24,
    "the handlers' places in the table");

/* A fault's entry: the forced reset. */
#define SMLM_CHIP_FAULT_ENTRY	smlm_rp2_force_reset

/* The witness, in the bank the linker script gives it: no start clears it. */
[[gnu::section(".witness")]] volatile smlm_rp2040_witness_t
    smlm_rp2040_witness;

/*
 * Arms the watchdog with its longest timeout and a reset that leaves both
 * oscillators running, and leaves the mark in scratch register 4.
 */
[[gnu::always_inline]] static inline void
smlm_chip_arm_watchdog(uint32_t mark)
{
	watchdog_hw->ctrl = 0;
	psm_hw->wdsel = PSM_WDSEL_BITS &
	    ~(PSM_WDSEL_ROSC_BITS | PSM_WDSEL_XOSC_BITS);
	watchdog_hw->scratch[4] = mark;
	watchdog_hw->tick = WATCHDOG_TICK_ENABLE_BITS | TICK_CYCLES;
	watchdog_hw->load = SMLM_CHIP_WATCHDOG_LIMIT;
	watchdog_hw->ctrl = WATCHDOG_CTRL_ENABLE_BITS;
}

/*
 * The call into the boot ROM's reboot into BOOTSEL: both of its interfaces
 * enabled, no activity LED.  The ROM reboots through the watchdog and writes
 * scratch register 4, so the mark is gone before BOOTSEL runs.
 */
[[SMLM_CHIP_BOOT, noreturn]] static void
enter_bootsel(void)
{
	typedef void *(*lookup_t)(const uint16_t *table, uint32_t code);
	typedef void (*reset_usb_boot_t)(uint32_t pins, uint32_t disable);
	lookup_t lookup = (lookup_t)(uintptr_t)*ROM_TABLE_LOOKUP;
	const uint16_t *table = (const uint16_t *)(uintptr_t)*ROM_FUNC_TABLE;
	reset_usb_boot_t reset_usb_boot =
	    (reset_usb_boot_t)lookup(table, ROM_RESET_USB_BOOT);

	reset_usb_boot(0, 0);
	for (;;)
		;
}

/* Enters the loader, and says so in the record of the starts. */
[[gnu::always_inline, noreturn]] static inline void
smlm_chip_enter_loader(uint32_t reason)
{
	smlm_chip_record_loader(reason);
	enter_bootsel();
}

/* What a reset that the firmware makes needs before it: nothing on this chip. */
[[gnu::always_inline]] static inline void
smlm_chip_before_reset(void)
{
}

/* Whether the watchdog is fed at now: nothing on this chip stands against it. */
[[gnu::always_inline]] static inline bool
smlm_chip_feeds([[maybe_unused]] uint64_t now)
{
	return (true);
}

/*
 * What the watchdog rule needs before its decision: the crystal, which the ROM's
 * reboot waits for unbounded with the watchdog disarmed.  Starts it with the
 * board's longer start-up delay, or keeps it running when a watchdog reset left
 * it so, and waits until it is stable: the armed watchdog bounds the wait.
 */
[[SMLM_CHIP_BOOT]] static void
smlm_chip_before_decision(void)
{
	/*
	 * An ENABLE field of zero is no valid code, which leaves a running
	 * crystal enabled: this write only sets the range.
	 */
	xosc_hw->ctrl = XOSC_CTRL_FREQ_RANGE_VALUE_1_15MHZ;
	xosc_hw->startup = (XOSC_HZ / 1000u + 128u) / 256u *
	    PICO_XOSC_STARTUP_DELAY_MULTIPLIER;
	xosc_hw->ctrl = XOSC_CTRL_FREQ_RANGE_VALUE_1_15MHZ |
	    XOSC_CTRL_ENABLE_VALUE_ENABLE << XOSC_CTRL_ENABLE_LSB;
	while ((xosc_hw->status & XOSC_STATUS_STABLE_BITS) == 0)
		;
}

/*
 * The clocks of pico-sdk's default: clk_ref from the 12 MHz crystal, the
 * system PLL at 1500 MHz divided by six and two for clk_sys at 125 MHz,
 * the USB PLL at 48 MHz for clk_usb and clk_adc, clk_rtc divided down from
 * it, and clk_peri from clk_sys.  The glitchless clocks go back to their
 * reset sources first, since the PLLs they may run from are reset next.  Every
 * clock goes on while the cores sleep: the timer and the watchdog end a sleep.
 * Last, the tick of the timer and the watchdog, 1 us from the crystal.
 */
static void
smlm_chip_start_clocks(void)
{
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
	clock_configure_int_divider(clk_rtc, 0,
	    CLOCKS_CLK_RTC_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB, USB_CLK_HZ,
	    USB_CLK_HZ / RTC_HZ);
	clock_configure_undivided(clk_peri, 0,
	    CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS, SYS_CLK_HZ);
	clocks_hw->sleep_en0 = CLOCKS_SLEEP_EN0_BITS;
	clocks_hw->sleep_en1 = CLOCKS_SLEEP_EN1_BITS;
	watchdog_hw->tick = WATCHDOG_TICK_ENABLE_BITS | TICK_CYCLES;
}

/* The counter has the watchdog's own tick on this chip: they stand together. */
static inline void
smlm_chip_see_counter(void)
{
}

/* The reset of the pads and their bank leaves them at rest on this chip. */
static inline void
smlm_chip_rest_pads(void)
{
}

#endif
