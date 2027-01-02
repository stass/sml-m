/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The microphone of a board with an ESP32-S3, behind a converter that sends samples by I2S,
 * over the unit I2S1, which the firmware's devicetree names in the property microphone of its
 * node zephyr,user, and the second channel into the chip's DMA controller.  The glue of the SPI
 * bus (esp32s3_spi.c) has the first pair, and starts the controller for both before this file's
 * start.
 *
 * The unit makes the converter's three clocks, which has none at rest.  A frame is four places of
 * 16 bits, of which the unit keeps one, so what the DMA writes is a run as its user takes it.
 *
 * The DMA goes round the two runs.  It writes only a piece that is marked as its own, takes the
 * mark off behind the last byte, and halts at any other, with an error that interrupts.  The
 * mark is given back once the run was handed on.  So a handler that is late finds a DMA that
 * stands still, and no run is written while somebody reads it.
 *
 * The DMA may read the mark of the next piece while it still fills the one before it.  So a run
 * is two pieces, a body and a short tail, and the mark of the next run is not looked at before
 * the tail begins.
 */

#include <stdatomic.h>

#include <hal/dma_types.h>
#include <hal/gdma_channel.h>
#include <hal/gdma_ll.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/interrupt_controller/intc_esp32.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "board.h"
#include "esp32s3_i2s.h"
#include "smlm_zephyr.h"

#define	MICROPHONE	DT_PHANDLE(DT_PATH(zephyr_user), microphone)
#define	DMA		DT_NODELABEL(dma)

/* A driver of Zephyr's for the unit or for the DMA would take what is used here. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(MICROPHONE, reserved),
    "the unit of the microphone is reserved in the devicetree");
BUILD_ASSERT(DT_REG_ADDR(MICROPHONE) == DT_REG_ADDR(DT_NODELABEL(i2s1)),
    "the signals and the DMA's number here are I2S1's");
BUILD_ASSERT(DT_NODE_HAS_STATUS(DMA, disabled),
    "the channels of the DMA are nobody else's");

/* The devicetree lists the interrupts of the channels in pairs, in and then out. */
enum { UNIT = 1, CHANNEL = 1 };
#define	INTERRUPT	DT_IRQ_BY_IDX(DMA, 2, irq)
enum { ENDED = GDMA_LL_EVENT_RX_SUC_EOF, HALTED = GDMA_LL_EVENT_RX_DESC_ERROR };

/* The ring: two runs of two pieces each, of which the tail has so many bytes. */
enum { RUNS = 2, BODY = 0, TAIL = 1, PIECES = 2, TAIL_BYTES = 16 };

/* The bits of a place, the places of a frame, and the clock's periods for a bit. */
enum { BITS = 16, PLACES = 4, CLOCKS_A_BIT = 4, RATE = 16000 };
BUILD_ASSERT(SMLM_ZEPHYR_MICROPHONE_PLACE < PLACES &&
    SMLM_ZEPHYR_MICROPHONE_BITS == BITS, "a microphone has a place of its bits");

static i2s_dev_t *const unit = &I2S1;
static gdma_dev_t *const dma = &GDMA;

static dma_descriptor_t ring[RUNS][PIECES];

/* What the DMA fills, from a start to a stop; no run at any other time. */
static struct {
	int16_t		*runs[RUNS];
	uint32_t	 bytes;		/* of a run */
	uint32_t	 filling;	/* the run that the next report is of */
} microphone;

/* ---- the pads ------------------------------------------------------------ */

static void
show_clocks(bool on)
{
	smlm_esp32s3_show(SMLM_ZEPHYR_MICROPHONE_MASTER,
	    on ? I2S1_MCLK_OUT_IDX : SIG_GPIO_OUT_IDX);
	smlm_esp32s3_show(SMLM_ZEPHYR_MICROPHONE_WORD,
	    on ? I2S1I_WS_OUT_IDX : SIG_GPIO_OUT_IDX);
	smlm_esp32s3_show(SMLM_ZEPHYR_MICROPHONE_CLOCK,
	    on ? I2S1I_BCK_OUT_IDX : SIG_GPIO_OUT_IDX);
}

/* ---- the DMA ------------------------------------------------------------- */

/* The fences have the whole run read before the marks, and the tail's mark before the body's. */
static void
give_run(uint32_t run)
{
	atomic_thread_fence(memory_order_seq_cst);
	ring[run][TAIL].dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA;
	atomic_thread_fence(memory_order_seq_cst);
	ring[run][BODY].dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA;
	atomic_thread_fence(memory_order_seq_cst);
}

static bool
is_full(uint32_t run)
{
	const volatile dma_descriptor_t *const tail = &ring[run][TAIL];

	if (tail->dw0.owner == DMA_DESCRIPTOR_BUFFER_OWNER_DMA)
		return (false);
	atomic_thread_fence(memory_order_seq_cst);
	return (true);
}

static void
lay_ring(void)
{
	const uint32_t body = microphone.bytes - TAIL_BYTES;

	for (uint32_t i = 0; i < RUNS; i++) {
		uint8_t *const bytes = (uint8_t *)microphone.runs[i];

		ring[i][BODY] = (dma_descriptor_t){ .dw0 = { .size = body }, .buffer = bytes,
			.next = &ring[i][TAIL] };
		ring[i][TAIL] = (dma_descriptor_t){ .dw0 = { .size = TAIL_BYTES },
			.buffer = bytes + body, .next = &ring[(i + 1) % RUNS][BODY] };
		give_run(i);
	}
}

/* ---- the receiver -------------------------------------------------------- */

static void
halt(void)
{
	i2s_ll_rx_stop(unit);
	gdma_ll_rx_reset_channel(dma, CHANNEL);
	gdma_ll_rx_clear_interrupt_status(dma, CHANNEL, ENDED | HALTED);
}

/* The receiver, which stands still, begins with the first run. */
static void
begin(void)
{
	lay_ring();
	microphone.filling = 0;
	i2s_ll_rx_reset(unit);
	i2s_ll_rx_reset_fifo(unit);
	i2s_ll_rx_set_eof_num(unit, (int)microphone.bytes);
	gdma_ll_rx_set_desc_addr(dma, CHANNEL, (uint32_t)(uintptr_t)&ring[0][BODY]);
	gdma_ll_rx_start(dma, CHANNEL);
	i2s_ll_rx_start(unit);
}

/*
 * Hands on each run that is full, and gives it back.  A halt is looked at before the runs, as
 * one behind them tells of itself once more.
 */
static void
handler(void *unused)
{
	const bool has_halted =
	    (gdma_ll_rx_get_interrupt_status(dma, CHANNEL, true) & HALTED) != 0;

	(void)unused;
	gdma_ll_rx_clear_interrupt_status(dma, CHANNEL, ENDED);
	while (microphone.runs[0] != NULL && is_full(microphone.filling)) {
		smlm_zephyr_microphone_full(microphone.filling);
		if (microphone.runs[0] == NULL)
			return;
		give_run(microphone.filling);
		microphone.filling = (microphone.filling + 1) % RUNS;
	}
	if (microphone.runs[0] == NULL || !has_halted)
		return;
	smlm_zephyr_microphone_missed();
	if (microphone.runs[0] == NULL)
		return;
	halt();
	begin();
}

/* A quarter of the clock is 1.024 MHz, 64 bits for each of 16,000 frames a second. */
static void
set_form(void)
{
	i2s_ll_rx_enable_clock(unit);
	i2s_ll_mclk_bind_to_rx_clk(unit);
	i2s_ll_rx_clk_set_src(unit, I2S_CLK_SRC_PLL_160M);
	i2s_ll_rx_set_mclk(unit, &smlm_esp32s3_i2s_clock);
	i2s_ll_rx_set_bck_div_num(unit, CLOCKS_A_BIT);
	i2s_ll_rx_set_slave_mod(unit, false);
	i2s_ll_rx_enable_tdm(unit);
	i2s_ll_rx_set_sample_bit(unit, BITS, BITS);
	i2s_ll_rx_set_half_sample_bit(unit, PLACES / 2 * BITS);
	i2s_ll_rx_set_ws_width(unit, PLACES / 2 * BITS);
	i2s_ll_rx_set_ws_idle_pol(unit, false);
	i2s_ll_rx_enable_msb_shift(unit, true);
	i2s_ll_rx_enable_left_align(unit, true);
	i2s_ll_rx_enable_big_endian(unit, false);
	i2s_ll_rx_set_bit_order(unit, false);
	i2s_ll_rx_set_pcm_type(unit, I2S_PCM_DISABLE);
	i2s_ll_rx_enable_mono_mode(unit, true);
	i2s_ll_rx_set_chan_num(unit, PLACES);
	i2s_ll_rx_set_active_chan_mask(unit, 1u << SMLM_ZEPHYR_MICROPHONE_PLACE);
}

static int
receiver_ready(void)
{
	const uint32_t before = irq_lock();

	/* The registers of the clocks and of the resets are every unit's. */
	i2s_ll_enable_bus_clock(UNIT, true);
	i2s_ll_reset_register(UNIT);
	i2s_ll_enable_core_clock(unit, true);
	irq_unlock(before);
	set_form();
	halt();
	gdma_ll_rx_connect_to_periph(dma, CHANNEL, SOC_GDMA_TRIG_PERIPH_I2S1);
	gdma_ll_rx_enable_owner_check(dma, CHANNEL, true);
	gdma_ll_rx_enable_interrupt(dma, CHANNEL, ENDED | HALTED, true);
	if (esp_intr_alloc(INTERRUPT, ESP_INTR_FLAG_LEVEL1, handler, NULL,
	    NULL) != 0)
		k_panic();
	return (0);
}

SYS_INIT(receiver_ready, APPLICATION, 1);

void
smlm_zephyr_microphone_stop(void)
{
	show_clocks(false);
	halt();
	microphone.runs[0] = NULL;
}

/*
 * An engine's end rests the microphone by its reset.  Where a host left that out, it is at
 * work still.
 */
void
smlm_zephyr_microphone_open(void)
{
	const uint32_t before = smlm_zephyr_microphone_lock();

	smlm_zephyr_microphone_stop();
	smlm_zephyr_microphone_unlock(before);
	smlm_esp32s3_take(SMLM_ZEPHYR_MICROPHONE_MASTER);
	smlm_esp32s3_take(SMLM_ZEPHYR_MICROPHONE_WORD);
	smlm_esp32s3_take(SMLM_ZEPHYR_MICROPHONE_CLOCK);
	smlm_zephyr_pin_claim(SMLM_ZEPHYR_MICROPHONE_DATA, false, false);
	gpio_ll_set_input_signal_matrix_source(&GPIO, I2S1I_SD_IN_IDX,
	    SMLM_ZEPHYR_MICROPHONE_DATA, false);
	smlm_zephyr_microphone_wake();
}

void
smlm_zephyr_microphone_start(int16_t *first, int16_t *second, uint32_t count, uint32_t rate)
{
	if (rate != RATE || count * sizeof(int16_t) <= TAIL_BYTES)
		k_panic();
	microphone.runs[0] = first;
	microphone.runs[1] = second;
	microphone.bytes = count * sizeof(int16_t);
	show_clocks(true);
	begin();
}

uint32_t
smlm_zephyr_microphone_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_microphone_unlock(uint32_t before)
{
	irq_unlock(before);
}
