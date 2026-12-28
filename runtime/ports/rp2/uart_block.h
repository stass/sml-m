/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hardware that a serial line of the port has, as its driver (uart.c) uses it:
 * one of the chip's two UARTs, a pad for each half, and a time of the alarm that the
 * port's drivers share.  A host test of the driver has a model in place of this file.
 *
 * The RP2040's datasheet gives the UART (4.2) and the function of each pad (2.19.2),
 * and the RP2350 has the same registers.  One bit of UARTLCR_H enables the two queues
 * together and empties both as it goes off, so only begin writes that register.
 */

#ifndef SMLM_RP2_UART_BLOCK_H
#define	SMLM_RP2_UART_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/resets.h"
#include "hardware/structs/uart.h"
#include "hardware/sync.h"

#include "chip_registers.h"
#include "core.h"
#include "rp2.h"
#include "timer.h"

/* The clock of both UARTs, clk_peri, which the port runs from clk_sys undivided. */
#define	UART_BLOCK_CLOCK_HZ	SYS_CLK_HZ

/* The bytes that each of a UART's two queues holds. */
#define	UART_BLOCK_DEPTH	32u

/*
 * What a byte that was received is marked with: that it is damaged, or that bytes in
 * front of it found the queue full and are lost.
 */
#define	UART_BLOCK_DAMAGED						\
	(UART_UARTDR_FE_BITS | UART_UARTDR_PE_BITS | UART_UARTDR_BE_BITS)
#define	UART_BLOCK_OVERRUN	UART_UARTDR_OE_BITS

static inline uart_hw_t *
uart_block_registers(uint32_t uart)
{
	return ((uart_hw_t *)(uintptr_t)(UART0_BASE + uart *
	    (UART1_BASE - UART0_BASE)));
}

static inline uint32_t
uart_block_line(uint32_t uart)
{
	return (UART0_IRQ + uart);
}

/*
 * The UART out of its reset, with empty queues and neither half at work, at the
 * speed that its clock makes by this divider, in 64ths: eight bits, no parity and one
 * stop bit.  The receiver interrupts at a quarter of its queue, and the transmitter
 * as its own falls to an eighth.
 */
static inline void
uart_block_begin(uint32_t uart, uint32_t divider)
{
	uart_hw_t *const block = uart_block_registers(uart);
	const uint32_t bit = RESETS_RESET_UART0_BITS << uart;

	hw_set_bits(&resets_hw->reset, bit);
	hw_clear_bits(&resets_hw->reset, bit);
	while ((resets_hw->reset_done & bit) == 0)
		;
	block->ibrd = divider / 64;
	block->fbrd = divider % 64;
	/* Behind the divider, which this write takes over. */
	block->lcr_h = 3 << UART_UARTLCR_H_WLEN_LSB | UART_UARTLCR_H_FEN_BITS;
	block->ifls = 1 << UART_UARTIFLS_RXIFLSEL_LSB |
	    0 << UART_UARTIFLS_TXIFLSEL_LSB;
	block->cr = UART_UARTCR_UARTEN_BITS;
}

/* The receiver, or the transmitter, is at work from now on. */
static inline void
uart_block_receive(uint32_t uart)
{
	hw_set_bits(&uart_block_registers(uart)->cr, UART_UARTCR_RXE_BITS);
}

static inline void
uart_block_transmit(uint32_t uart)
{
	hw_set_bits(&uart_block_registers(uart)->cr, UART_UARTCR_TXE_BITS);
}

/* The pad becomes its half's, with its pull-up on. */
static inline void
uart_block_claim(uint32_t pad)
{
	pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_IE_BITS |
	    PADS_BANK0_GPIO0_SCHMITT_BITS | PADS_BANK0_GPIO0_PUE_BITS |
	    PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
	io_bank0_hw->io[pad].ctrl = SMLM_CHIP_UART_FUNCTION(pad) <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
}

/*
 * Whether the pad is still a UART's half, as an engine before left it; and the pad at
 * rest, of no function.  A receiver hears every pad that is given to it, so one that
 * was left would hold the line high for the next.
 */
static inline bool
uart_block_claimed(uint32_t pad)
{
	return ((io_bank0_hw->io[pad].ctrl & IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS) >>
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB == SMLM_CHIP_UART_FUNCTION(pad));
}

static inline void
uart_block_release(uint32_t pad)
{
	io_bank0_hw->io[pad].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_NULL <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	pads_bank0_hw->io[pad] = SMLM_CHIP_PAD_REST;
}

/* Bytes that arrive interrupt, a few of them once the line falls silent; or none do. */
static inline void
uart_block_listen(uint32_t uart, bool listens)
{
	const uint32_t bits = UART_UARTIMSC_RXIM_BITS | UART_UARTIMSC_RTIM_BITS;

	if (listens)
		hw_set_bits(&uart_block_registers(uart)->imsc, bits);
	else
		hw_clear_bits(&uart_block_registers(uart)->imsc, bits);
}

/* The transmitter interrupts as its queue falls to its level, or does not. */
static inline void
uart_block_ask_on(uint32_t uart, bool more)
{
	if (more)
		hw_set_bits(&uart_block_registers(uart)->imsc,
		    UART_UARTIMSC_TXIM_BITS);
	else
		hw_clear_bits(&uart_block_registers(uart)->imsc,
		    UART_UARTIMSC_TXIM_BITS);
}

/* Whether a byte waits in the receiver's queue; and the first, with its marks. */
static inline bool
uart_block_arrived(uint32_t uart)
{
	return ((uart_block_registers(uart)->fr & UART_UARTFR_RXFE_BITS) == 0);
}

static inline uint32_t
uart_block_take(uint32_t uart)
{
	return (uart_block_registers(uart)->dr);
}

/* Whether bytes have found the queue full since this was cleared. */
static inline bool
uart_block_overrun(uint32_t uart)
{
	return ((uart_block_registers(uart)->ris & UART_UARTRIS_OERIS_BITS) != 0);
}

static inline void
uart_block_clear_overrun(uint32_t uart)
{
	uart_block_registers(uart)->icr = UART_UARTICR_OEIC_BITS;
}

/* Room for a byte in the transmitter's queue, and the byte. */
static inline bool
uart_block_room(uint32_t uart)
{
	return ((uart_block_registers(uart)->fr & UART_UARTFR_TXFF_BITS) == 0);
}

static inline void
uart_block_send(uint32_t uart, uint8_t byte)
{
	uart_block_registers(uart)->dr = byte;
}

/* Until the last stop bit of what was sent is out. */
static inline bool
uart_block_busy(uint32_t uart)
{
	return ((uart_block_registers(uart)->fr & UART_UARTFR_BUSY_BITS) != 0);
}

/* The UART's interrupt line at the core. */
static inline void
uart_block_line_on(uint32_t uart)
{
	smlm_core_line_on(uart_block_line(uart));
}

static inline void
uart_block_line_off(uint32_t uart)
{
	smlm_core_line_off(uart_block_line(uart));
}

/* The driver is called with this UART once the time has come. */
static inline void
uart_block_look_at(uint32_t uart, uint64_t at)
{
	smlm_rp2_shared_alarm(SMLM_RP2_SHARED_SERIAL + uart, at);
}

#endif /* !SMLM_RP2_UART_BLOCK_H */
