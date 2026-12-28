/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hardware that the port's SPI bus has, as its driver (spi.c) uses it: one of the
 * chip's two SPI controllers, two channels of the DMA and one of its interrupt lines.
 * A host test of the driver has a model in place of this file.
 *
 * The RP2040's datasheet gives the controller (4.4), the DMA (2.5) and the function of
 * each pad (2.19.2), and the RP2350 has the same controller.
 */

#ifndef SMLM_RP2_SPI_BLOCK_H
#define	SMLM_RP2_SPI_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/regs/intctrl.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/dma_debug.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/resets.h"
#include "hardware/structs/spi.h"
#include "hardware/sync.h"
#include "pico/platform.h"

#include "chip_registers.h"
#include "core.h"

/* The clock of both controllers, clk_peri, which the port runs from clk_sys undivided. */
#define	SPI_BLOCK_CLOCK_HZ	SYS_CLK_HZ

/*
 * The channels: the first two are the color LEDs' generators', the next two a panel's
 * and the one behind them the recorder's.  The panel has the DMA's first line.
 */
enum { SPI_BLOCK_SENDS = 5, SPI_BLOCK_RECEIVES = 6 };
#define	SPI_BLOCK_LINE	DMA_IRQ_1

static inline spi_hw_t *
spi_block_registers(uint32_t spi)
{
	return ((spi_hw_t *)(uintptr_t)(SPI0_BASE + spi *
	    (SPI1_BASE - SPI0_BASE)));
}

/*
 * The controller out of its reset, with empty queues, each of which asks its channel,
 * and the receiving channel with an interrupt at its end.
 */
static inline void
spi_block_begin(uint32_t spi)
{
	const uint32_t bit = RESETS_RESET_SPI0_BITS << spi;

	hw_set_bits(&resets_hw->reset, bit);
	hw_clear_bits(&resets_hw->reset, bit);
	while ((resets_hw->reset_done & bit) == 0)
		;
	spi_block_registers(spi)->dmacr = SPI_SSPDMACR_TXDMAE_BITS |
	    SPI_SSPDMACR_RXDMAE_BITS;
	/*
	 * Any write: each channel counts what its queue has asked for from here on, and
	 * not what the controller asked for before its reset.
	 */
	dma_debug_hw->ch[SPI_BLOCK_SENDS].dbg_ctdreq = 0;
	dma_debug_hw->ch[SPI_BLOCK_RECEIVES].dbg_ctdreq = 0;
	dma_hw->ints1 = 1u << SPI_BLOCK_RECEIVES;
	hw_set_bits(&dma_hw->inte1, 1u << SPI_BLOCK_RECEIVES);
}

/* The pad becomes the controller's; the one that bytes come in by is pulled up. */
static inline void
spi_block_claim(uint32_t pad, bool pulled_up)
{
	pads_bank0_hw->io[pad] = PADS_BANK0_GPIO0_IE_BITS |
	    PADS_BANK0_GPIO0_SCHMITT_BITS |
	    (pulled_up ? PADS_BANK0_GPIO0_PUE_BITS : 0) |
	    PADS_BANK0_GPIO0_DRIVE_VALUE_4MA << PADS_BANK0_GPIO0_DRIVE_LSB;
	/* The controllers have the same function on each of their pads. */
	io_bank0_hw->io[pad].ctrl = IO_BANK0_GPIO18_CTRL_FUNCSEL_VALUE_SPI0_SCLK <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
}

/*
 * The clock divided by an even number from 2 to 254 and then by one from 1 to 256, in a
 * mode, and bytes of eight bits.  A controller that is at rest takes them while it is
 * off.  Its clock line may move here to the level at which the mode has it rest.
 */
static inline void
spi_block_clock(uint32_t spi, uint32_t even, uint32_t then, uint32_t mode)
{
	spi_hw_t *const block = spi_block_registers(spi);

	hw_clear_bits(&block->cr1, SPI_SSPCR1_SSE_BITS);
	block->cpsr = even;
	block->cr0 = (then - 1) << SPI_SSPCR0_SCR_LSB |
	    (mode & 1) << SPI_SSPCR0_SPH_LSB | (mode >> 1) << SPI_SSPCR0_SPO_LSB |
	    7u << SPI_SSPCR0_DSS_LSB;
	hw_set_bits(&block->cr1, SPI_SSPCR1_SSE_BITS);
}

/*
 * Sends count bytes and takes as many that arrive meanwhile: of each side they are a
 * run of bytes, or one that serves for all.  The channel that takes them is ready first.
 */
static inline void
spi_block_move(uint32_t spi, const volatile uint8_t *from, bool from_run,
    volatile uint8_t *to, bool to_run, uint32_t count)
{
	const uint32_t queue = (uint32_t)(uintptr_t)&spi_block_registers(spi)->dr;
	const uint32_t both = DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_BYTE <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB | DMA_CH0_CTRL_TRIG_EN_BITS;
	dma_channel_hw_t *const takes = &dma_hw->ch[SPI_BLOCK_RECEIVES];
	dma_channel_hw_t *const sends = &dma_hw->ch[SPI_BLOCK_SENDS];

	/* What is sent is in memory before the channel reads it. */
	__dmb();
	takes->read_addr = queue;
	takes->write_addr = (uint32_t)(uintptr_t)to;
	takes->transfer_count = count;
	takes->ctrl_trig = both |
	    (DREQ_SPI0_RX + spi * (DREQ_SPI1_RX - DREQ_SPI0_RX)) <<
	    DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    SPI_BLOCK_RECEIVES << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    (to_run ? DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS : 0);
	sends->read_addr = (uint32_t)(uintptr_t)from;
	sends->write_addr = queue;
	sends->transfer_count = count;
	sends->ctrl_trig = both |
	    (DREQ_SPI0_TX + spi * (DREQ_SPI1_TX - DREQ_SPI0_TX)) <<
	    DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    SPI_BLOCK_SENDS << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    (from_run ? DMA_CH0_CTRL_TRIG_INCR_READ_BITS : 0);
}

/* What an interrupt tells of the receiving channel, which it is not told again. */
typedef enum spi_block_end {
	SPI_BLOCK_NOT_YET,	/* it is at work still, or was not */
	SPI_BLOCK_THROUGH,	/* it has taken every byte */
	SPI_BLOCK_HALTED	/* an error of the bus of memory has stopped it */
} spi_block_end_t;

static inline spi_block_end_t
spi_block_end(void)
{
	const uint32_t bit = 1u << SPI_BLOCK_RECEIVES;

	if ((dma_hw->ints1 & bit) == 0)
		return (SPI_BLOCK_NOT_YET);
	dma_hw->ints1 = bit;
	/* What it has written is there to be read. */
	__dmb();
	if ((dma_hw->ch[SPI_BLOCK_RECEIVES].ctrl_trig &
	    DMA_CH0_CTRL_TRIG_AHB_ERROR_BITS) != 0)
		return (SPI_BLOCK_HALTED);
	return (SPI_BLOCK_THROUGH);
}

/* Whether the last clock is still to end. */
static inline bool
spi_block_clocking(uint32_t spi)
{
	return ((spi_block_registers(spi)->sr & SPI_SSPSR_BSY_BITS) != 0);
}

/* Lets a microsecond pass at the least, and a few cycles more. */
static inline void
spi_block_pause(void)
{
	busy_wait_at_least_cycles(SYS_CLK_HZ / 1000000);
}

/* The DMA's line at the core, on or off; and its interrupt with no end of a channel. */
static inline void
spi_block_line_on(void)
{
	smlm_core_line_on(SPI_BLOCK_LINE);
}

static inline void
spi_block_line_off(void)
{
	smlm_core_line_off(SPI_BLOCK_LINE);
}

static inline void
spi_block_pend(void)
{
	smlm_core_line_pend(SPI_BLOCK_LINE);
}

#endif /* !SMLM_RP2_SPI_BLOCK_H */
