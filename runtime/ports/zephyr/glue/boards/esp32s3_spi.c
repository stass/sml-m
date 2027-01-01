/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus over the ESP32-S3's controller SPI2, which the firmware's devicetree names in
 * the property spi-bus of its node zephyr,user, and the first pair of channels of the
 * chip's DMA controller, which moves a room between memory and the controller.
 *
 * The controller has its pads from the first exchange on and holds them at rest between
 * two, the clock at the level of the last mode and the data out low.  Its clock is 80 MHz
 * by a whole number.
 *
 * A transfer ends at its count, and then interrupts.  Where the DMA is behind with the bytes
 * that go out, the maker's texts disagree: the clock goes on to the count with other bytes,
 * or it stops for good.  So that interrupts too and is the end of the move, and the
 * controller is reset then, which ends the transfer either way.
 *
 * Out and in go by one transfer each, both of the kind that sends and receives at once.
 * What a transfer has no use for is left out: what comes while the room goes out is
 * dropped, and what goes out while a reply comes in is the controller's own 64 bytes, over
 * and over, which are made zero for each reply: no text says that nothing else writes them.
 */

#include <stdatomic.h>

#include <hal/dma_types.h>
#include <hal/gdma_channel.h>
#include <hal/gdma_ll.h>
#include <hal/gpio_ll.h>
#include <hal/spi_ll.h>
#include <soc/gpio_sig_map.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/interrupt_controller/intc_esp32.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "board.h"
#include "smlm_zephyr.h"

#define	BUS	DT_PHANDLE(DT_PATH(zephyr_user), spi_bus)

/* A driver of Zephyr's for the controller or for the DMA would take what is used here. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(BUS, reserved),
    "the bus of programs is reserved in the devicetree");
BUILD_ASSERT(DT_REG_ADDR(BUS) == DT_REG_ADDR(DT_NODELABEL(spi2)),
    "the signals and the DMA's number here are SPI2's");
BUILD_ASSERT(DT_NODE_HAS_STATUS(DT_NODELABEL(dma), disabled),
    "the channels of the DMA are nobody else's");

enum { CORE_MHZ = 80, HOST = SPI2_HOST, CHANNEL = 0, OWN_BYTES = 64 };

/*
 * The clock is divided twice: by a count of 2 to 64, half of it high, and before that by a
 * number up to 16, which is 1 for every divisor that the count alone makes.
 */
enum { MOST_COUNT = 64, MOST_BEFORE = 16 };
BUILD_ASSERT(CORE_MHZ * 1000000 / SMLM_ZEPHYR_SPI_SLOWEST <= MOST_COUNT * MOST_BEFORE,
    "the slowest clock is one that the controller makes");

static spi_dev_t *const spi = &GPSPI2;
static gdma_dev_t *const dma = &GDMA;

static struct {
	dma_descriptor_t	piece;	/* the room, as the DMA is told of it */
	uint32_t		divisor, mode;	/* of the exchange that is open */
	bool			sends;	/* the move on the wire is out */
	bool			ended;	/* the interrupt that is being served told of its end */
	bool			behind;	/* and that the DMA was behind with a byte */
} bus;

/* ---- the clock ----------------------------------------------------------- */

/* The least number for the divider before the count with which the two make divisor. */
static uint32_t
before_count(uint32_t divisor)
{
	uint32_t before = 1;

	while (divisor % before != 0 || divisor / before > MOST_COUNT)
		before++;
	return (before);
}

uint32_t
smlm_zephyr_spi_divisor(uint32_t rate)
{
	const uint32_t core = CORE_MHZ * 1000000;
#ifndef SMLM_ZEPHYR_SEED_RATE_ABOVE
	uint32_t divisor = core / rate + (core % rate != 0);
#else
	/* Seeded fault: a clock that is above the line's. */
	uint32_t divisor = core / rate - 1;
#endif

	if (divisor < 2)
		return (2);
	while (before_count(divisor) > MOST_BEFORE)
		divisor++;
	return (divisor);
}

uint32_t
smlm_zephyr_spi_half_us(uint32_t divisor)
{
	return (DIV_ROUND_UP(divisor, 2 * CORE_MHZ));
}

static void
set_clock(uint32_t divisor)
{
	const uint32_t before = before_count(divisor);
	const uint32_t count = divisor / before;
	typeof(spi->clock) clock = { .clkdiv_pre = before - 1, .clkcnt_n = count - 1,
		.clkcnt_h = count / 2 - 1, .clkcnt_l = count - 1 };
	const spi_ll_clock_val_t value = clock.val;

	spi_ll_master_set_clock_by_reg(spi, &value);
}

/* ---- the interrupt ------------------------------------------------------- */

static void
controller_handler(void *unused)
{
	(void)unused;
	bus.behind = bus.sends && spi_ll_get_intr(spi, SPI_LL_INTR_OUT_EMPTY);
	bus.ended = bus.behind || spi_ll_usr_is_done(spi);
	spi_ll_clear_int_stat(spi);
	spi_ll_clear_intr(spi, SPI_LL_INTR_OUT_EMPTY);
	smlm_zephyr_spi_event();
}

/* The controller as after the power, with what holds for every transfer. */
static void
controller_reset(void)
{
	const uint32_t before = irq_lock();

	/* The register of the resets is every controller's. */
	spi_ll_reset_register(HOST);
	irq_unlock(before);
	spi_ll_enable_clock(HOST, true);
	spi_ll_master_init(spi);
	spi_ll_master_select_cs(spi, -1);
	spi_ll_set_half_duplex(spi, false);
	spi_ll_set_data_pin_idle_level(spi, false);
	/*
	 * A queue that is empty or full at a wrong time would end a transfer, as the reset has
	 * it, and no text says that the end is told then.
	 */
	spi->user1.mst_wfull_err_end_en = 0;
	spi->user2.mst_rempty_err_end_en = 0;
	spi_ll_clear_int_stat(spi);
	spi_ll_enable_int(spi);
}

static int
bus_ready(void)
{
	const uint32_t before = irq_lock();

	spi_ll_enable_bus_clock(HOST, true);
	gdma_ll_enable_bus_clock(0, true);
	gdma_ll_reset_register(0);
	irq_unlock(before);
	controller_reset();
	gdma_ll_force_enable_reg_clock(dma, true);
	gdma_ll_tx_connect_to_periph(dma, CHANNEL, SOC_GDMA_TRIG_PERIPH_SPI2);
	gdma_ll_rx_connect_to_periph(dma, CHANNEL, SOC_GDMA_TRIG_PERIPH_SPI2);
	if (esp_intr_alloc(DT_IRQN(BUS), ESP_INTR_FLAG_LEVEL1, controller_handler, NULL,
	    NULL) != 0)
		k_panic();
	return (0);
}

SYS_INIT(bus_ready, APPLICATION, 0);

/* The end of a transfer that never was: the vendor's own driver begins its work so. */
void
smlm_zephyr_spi_pend(void)
{
	spi_ll_set_int_stat(spi);
}

/* ---- the pads ------------------------------------------------------------ */

/* The controller's level goes to a pad that is an output whatever the controller does. */
static void
take_output(uint32_t pad, uint32_t signal)
{
	smlm_zephyr_pin_drive(pad, false);
	gpio_ll_set_output_enable_ctrl(&GPIO, (uint8_t)pad, false, false);
	gpio_ll_set_output_signal_matrix_source(&GPIO, pad, signal, false);
}

void
smlm_zephyr_spi_claim(uint32_t clock, uint32_t out, uint32_t in)
{
	take_output(clock, FSPICLK_OUT_IDX);
	take_output(out, FSPID_OUT_IDX);
	/* No report is ever asked for of this one. */
	smlm_zephyr_pin_claim(in, true, false);
	gpio_ll_set_input_signal_matrix_source(&GPIO, FSPIQ_IN_IDX, in, false);
}

void
smlm_zephyr_spi_open(uint32_t divisor, uint32_t mode)
{
	bus.divisor = divisor;
	bus.mode = mode;
	set_clock(divisor);
	spi_ll_master_set_mode(spi, (uint8_t)mode);
	spi_ll_apply_config(spi);
}

/* The controller holds its lines at rest, so there is nothing to turn off. */
void
smlm_zephyr_spi_close(void)
{
}

/* ---- a move -------------------------------------------------------------- */

/*
 * The one piece of memory of a move, which the DMA's channel is told to begin with: count
 * bytes, all of them filled for a move out and none for one in.
 */
static uint32_t
piece_of(const uint8_t *bytes, uint32_t count, bool filled)
{
	bus.piece = (dma_descriptor_t){ .dw0 = { .size = count, .length = filled ? count : 0,
		.suc_eof = filled, .owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA },
		.buffer = (void *)(uintptr_t)bytes };
	/* The DMA reads the piece as soon as it is started. */
	atomic_thread_fence(memory_order_seq_cst);
	return ((uint32_t)(uintptr_t)&bus.piece);
}

/*
 * What an earlier move left in the queues goes, and the DMA has one way to the controller.
 * The channel's own queue was emptied before this: what it held would go out first.
 */
static void
connect(bool sends)
{
	bus.sends = sends;
	spi_ll_dma_tx_fifo_reset(spi);
	spi_ll_cpu_tx_fifo_reset(spi);
	spi_ll_dma_rx_fifo_reset(spi);
	spi_ll_dma_tx_enable(spi, sends);
	spi_ll_dma_rx_enable(spi, !sends);
}

/*
 * The clock begins, behind the start of the DMA, which fills its queue while the controller
 * takes its settings.  What went wrong before that is no fault of the move.
 */
static void
begin(uint32_t count)
{
#ifndef SMLM_ZEPHYR_SEED_ONES_SENT
	spi_ll_enable_mosi(spi, true);
#else
	/* Seeded fault: the line is let go while a reply comes in. */
	spi_ll_enable_mosi(spi, bus.sends);
#endif
	spi_ll_enable_miso(spi, !bus.sends);
	spi_ll_set_mosi_bitlen(spi, count * 8);
	spi_ll_apply_config(spi);
	spi_ll_clear_intr(spi, SPI_LL_INTR_OUT_EMPTY | SPI_LL_INTR_IN_FULL);
#ifndef SMLM_ESP32S3_SEED_STALL_UNHEARD
	/* Left out by a seeded fault: a move out that stops short of its count is told of. */
	if (bus.sends)
		spi_ll_enable_intr(spi, SPI_LL_INTR_OUT_EMPTY);
	else
		spi_ll_disable_intr(spi, SPI_LL_INTR_OUT_EMPTY);
#endif
	spi_ll_user_start(spi);
}

void
smlm_zephyr_spi_send(const uint8_t *bytes, uint32_t count)
{
	gdma_ll_tx_reset_channel(dma, CHANNEL);
	connect(true);
	gdma_ll_tx_set_desc_addr(dma, CHANNEL, piece_of(bytes, count, true));
	gdma_ll_tx_start(dma, CHANNEL);
	begin(count);
}

void
smlm_zephyr_spi_receive(uint8_t *bytes, uint32_t wanted)
{
	static const uint8_t zeros[OWN_BYTES];

	gdma_ll_rx_reset_channel(dma, CHANNEL);
	gdma_ll_rx_clear_interrupt_status(dma, CHANNEL, UINT32_MAX);
	connect(false);
	spi_ll_write_buffer(spi, zeros, 8 * sizeof(zeros));
	gdma_ll_rx_set_desc_addr(dma, CHANNEL, piece_of(bytes, wanted, false));
	gdma_ll_rx_start(dma, CHANNEL);
	begin(wanted);
}

/*
 * The bytes of a reply that are in memory.  The wire's end is told while the last of them
 * are still on their way there, and the DMA tells the end of that.  Where bytes were lost
 * it may never do so.  Then it is waited for no longer than this, and the channel is taken
 * from the room, which has another holder soon.
 */
static uint32_t
arrived(void)
{
	enum { ARRIVED_US = 16 };

#ifndef SMLM_ESP32S3_SEED_WIRE_IS_MEMORY
	for (uint32_t us = 0; us < ARRIVED_US && (gdma_ll_rx_get_interrupt_status(dma,
	    CHANNEL, true) & GDMA_LL_EVENT_RX_SUC_EOF) == 0; us++)
		k_busy_wait(1);
	if ((gdma_ll_rx_get_interrupt_status(dma, CHANNEL, true) &
	    GDMA_LL_EVENT_RX_SUC_EOF) == 0 || spi_ll_get_intr(spi, SPI_LL_INTR_IN_FULL)) {
		gdma_ll_rx_reset_channel(dma, CHANNEL);
		return (0);
	}
	atomic_thread_fence(memory_order_seq_cst);
#endif
#if defined(SMLM_ESP32S3_SEED_WIRE_IS_MEMORY) || defined(SMLM_ESP32S3_SEED_LENGTH_UNREAD)
	/* Seeded faults: the end of the wire, or of the DMA's work, taken for every byte. */
	return (bus.piece.dw0.size);
#else
	return (bus.piece.dw0.length);
#endif
}

/*
 * Where the DMA was behind, no byte counts as sent.  The reset stops the clock, whose line
 * may move once under the select that is still low, in an exchange that has failed.
 */
bool
smlm_zephyr_spi_moved(uint32_t *count)
{
	if (!bus.ended)
		return (false);
	bus.ended = false;
	if (!bus.sends) {
		*count = arrived();
	} else if (bus.behind) {
		controller_reset();
		smlm_zephyr_spi_open(bus.divisor, bus.mode);
		gdma_ll_tx_reset_channel(dma, CHANNEL);
		*count = 0;
	} else {
		*count = bus.piece.dw0.size;
	}
	return (true);
}

/* ---- the kernel ---------------------------------------------------------- */

void
smlm_zephyr_spi_pause(uint32_t us)
{
	k_busy_wait(us);
}

uint32_t
smlm_zephyr_spi_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_spi_unlock(uint32_t before)
{
	irq_unlock(before);
}
