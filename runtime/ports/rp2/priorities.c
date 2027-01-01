/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The priority of each interrupt line, which startup hands to the interrupt
 * controller before any line is on and nothing changes: 0x00 first, 0xc0 last.
 * The stack bound reads this table and the vector table to know which handlers can
 * interrupt one another.
 *
 * The engine's alarm comes before every other line, a test device's and the PWM
 * outputs' behind it, then the idle's wake.  What may wait is last: USB's work, the
 * end of a strip's or a panel's frame and of a turn of timed pulses, an input's level
 * and all of the I2C and the SPI bus.  A line that is not named is never on.  The chips of the
 * port have the same devices on lines of other numbers, so they share the table.
 */

#include "chip_registers.h"
#include "core.h"
#include "dma_channels.h"
#include "rp2.h"
#include "timer.h"

static_assert(SMLM_RP2_CHANNELS <= NUM_DMA_CHANNELS,
    "more channels of the DMA than the chip has");

enum { ENGINE = 0x00, DEVICE = 0x40, WAKE = 0x80, LAST = 0xc0 };

const uint8_t smlm_rp2_priorities[SMLM_CORE_LINES] = {
	[SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_ENGINE)] = ENGINE,
	[SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_DEVICE)] = DEVICE,
	[SMLM_CHIP_PWM_LINE] = DEVICE,
	[SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_WAKE)] = WAKE,
	[SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_SHARED)] = LAST,
	[DMA_IRQ_0] = LAST,
	[DMA_IRQ_1] = LAST,
	[USBCTRL_IRQ] = LAST,
	[PIO0_IRQ_0] = LAST,
	[PIO0_IRQ_1] = LAST,
	[SMLM_CHIP_RECORDER_LINE] = LAST,
#ifndef SMLM_RP2_SEED_PRIORITY_APART
	[IO_IRQ_BANK0] = LAST,
#else
	/*
	 * Seeded fault: an input's handler that interrupts USB's.  No other line has its
	 * number, so the bound counts one handler more, whatever each of them takes.  A
	 * core that reads the two highest bits alone takes it for WAKE, before USB's too.
	 */
	[IO_IRQ_BANK0] = (WAKE + LAST) / 2,
#endif
	[I2C0_IRQ] = LAST,
	[I2C1_IRQ] = LAST,
	[UART0_IRQ] = LAST,
	[UART1_IRQ] = LAST,
};
