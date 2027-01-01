/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2S transmitter over the ESP32-S3's unit I2S0, which the firmware's devicetree names in
 * the property speaker of its node zephyr,user, and the second channel out of the chip's DMA
 * controller.  The glue of the SPI bus (esp32s3_spi.c) has the first pair, and starts the
 * controller for both before this file's start.
 *
 * The DMA reads its pieces of memory in a ring and never ends by itself.  It reads only a
 * piece that is marked as its own and halts at any other, with an error that interrupts.  So a
 * run that it is not given in time is silence and no repeat, and a processor that hangs
 * leaves it nothing to read behind the runs that it has.  It writes no memory: the marks are
 * taken back here, at each run's report.
 *
 * The DMA may read the mark of the next piece while it still sends the one before it.  So a
 * run is two pieces, a body and a short tail: the mark of the next run is not looked at before
 * the tail begins.  By then the run behind a beginning is there, as the queues take less at
 * once than a body.  And the ring has a run more than the hardware is ever given, so the one
 * behind the last is always marked as the processor's.
 *
 * With I2S_TX_STOP_EN both clocks stop when the queue is empty.  At rest the pads show the
 * plain level that is set at them, low, and not the unit's.
 */

#include <stdatomic.h>

#include <hal/dma_types.h>
#include <hal/gdma_channel.h>
#include <hal/gdma_ll.h>
#include <hal/gpio_ll.h>
#include <hal/i2s_ll.h>
#include <soc/gpio_sig_map.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/interrupt_controller/intc_esp32.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>

#include "smlm_zephyr.h"

#define	SPEAKER	DT_PHANDLE(DT_PATH(zephyr_user), speaker)
#define	DMA	DT_NODELABEL(dma)

/* A driver of Zephyr's for the unit or for the DMA would take what is used here. */
BUILD_ASSERT(DT_NODE_HAS_STATUS(SPEAKER, reserved),
    "the unit of the speaker is reserved in the devicetree");
BUILD_ASSERT(DT_REG_ADDR(SPEAKER) == DT_REG_ADDR(DT_NODELABEL(i2s0)),
    "the signals and the DMA's number here are I2S0's");
BUILD_ASSERT(DT_NODE_HAS_STATUS(DMA, disabled),
    "the channels of the DMA are nobody else's");

/* The devicetree lists the interrupts of the channels in pairs, in and then out. */
enum { UNIT = 0, CHANNEL = 1 };
#define	INTERRUPT	DT_IRQ_BY_IDX(DMA, 3, irq)
enum { ENDED = GDMA_LL_EVENT_TX_EOF, HALTED = GDMA_LL_EVENT_TX_DESC_ERROR };

/* The ring: runs of two pieces each, of which the tail has so many bytes. */
enum { RUNS = SMLM_ZEPHYR_I2S_RUNS + 1, BODY = 0, TAIL = 1, PIECES = 2, TAIL_BYTES = 16,
	BODY_BYTES = SMLM_ZEPHYR_I2S_RUN_BYTES - TAIL_BYTES };

/* What the DMA's three queues and the unit's hold at most, by the chip's manual. */
enum { QUEUES_BYTES = 24 + 128 + 16 + 64 * 4 };
BUILD_ASSERT(QUEUES_BYTES < BODY_BYTES,
    "the run behind a beginning is there before the tail is read");
BUILD_ASSERT(QUEUES_BYTES + TAIL_BYTES < SMLM_ZEPHYR_I2S_RUN_BYTES,
    "what a stop drops is of the last run");

/* The bits of a channel, and the channels of a frame. */
enum { BITS = 16, SLOTS = 2 };

static i2s_dev_t *const unit = &I2S0;
static gdma_dev_t *const dma = &GDMA;

static dma_descriptor_t ring[RUNS][PIECES];

static struct {
	uint32_t	clock, word, data;	/* the pads */
	uint32_t	first;		/* the oldest run that is not reported */
	uint32_t	count;		/* of those */
	uint32_t	sent;		/* of them, which the DMA reads no more */
	bool		taken;		/* the pads are driven */
	bool		running;	/* the DMA was started, and no halt was seen since */
} i2s;

/* ---- the pads ------------------------------------------------------------ */

static void
show(uint32_t pad, uint32_t signal)
{
	gpio_ll_set_output_signal_matrix_source(&GPIO, pad, signal, false);
}

/* The bit clock goes first and comes last: it is never there without the other. */
static void
rest(void)
{
	if (!i2s.taken)
		return;
	show(i2s.clock, SIG_GPIO_OUT_IDX);
	show(i2s.word, SIG_GPIO_OUT_IDX);
	show(i2s.data, SIG_GPIO_OUT_IDX);
}

static void
take(uint32_t pad)
{
	smlm_zephyr_pin_drive(pad, false);
	gpio_ll_set_output_enable_ctrl(&GPIO, (uint8_t)pad, false, false);
}

static void
connect(void)
{
	if (!i2s.taken) {
		take(i2s.clock);
		take(i2s.word);
		take(i2s.data);
		i2s.taken = true;
	}
	show(i2s.data, I2S0O_SD_OUT_IDX);
	show(i2s.word, I2S0O_WS_OUT_IDX);
	show(i2s.clock, I2S0O_BCK_OUT_IDX);
}

/* ---- the DMA ------------------------------------------------------------- */

/*
 * Stops the DMA, which then has no run any more: each that it had counts as sent, and what it
 * was about to tell of them is dropped.  The handler reports them when it comes next.
 */
static void
halt(void)
{
	gdma_ll_tx_reset_channel(dma, CHANNEL);
	gdma_ll_tx_clear_interrupt_status(dma, CHANNEL, ENDED | HALTED);
	i2s.running = false;
	i2s.sent = i2s.count;
}

static bool
has_halted(void)
{
	return ((gdma_ll_tx_get_interrupt_status(dma, CHANNEL, true) & HALTED) != 0);
}

/*
 * The body's mark gives both pieces, as the DMA comes to a tail by its body alone.  The fences
 * have all that it then reads in memory before the mark, and the mark before its start.
 */
static void
give_run(dma_descriptor_t run[PIECES], const uint8_t *bytes)
{
	run[BODY].buffer = (void *)(uintptr_t)bytes;
	run[TAIL].buffer = (void *)(uintptr_t)(bytes + BODY_BYTES);
	atomic_thread_fence(memory_order_seq_cst);
	run[BODY].dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA;
	atomic_thread_fence(memory_order_seq_cst);
}

/*
 * The runs that the DMA has sent, by the last piece that it told of.  A run is told of once its
 * last byte is read from memory.
 */
static void
count_sent(void)
{
	const uint32_t last = gdma_ll_tx_get_eof_desc_addr(dma, CHANNEL);

	for (uint32_t i = i2s.sent; i < i2s.count; i++)
		if ((uint32_t)(uintptr_t)&ring[(i2s.first + i) % RUNS][TAIL] == last)
			i2s.sent = i + 1;
}

/*
 * Each run is reported once, in order, with its mark taken back.  A report may bring the next
 * run, or begin the hardware anew, by which every run before it counts as sent.
 */
static void
handler(void *unused)
{
	(void)unused;
	gdma_ll_tx_clear_interrupt_status(dma, CHANNEL, ENDED);
	if (has_halted())
		halt();
	else
		count_sent();
	while (i2s.sent > 0) {
		ring[i2s.first][BODY].dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_CPU;
		i2s.first = (i2s.first + 1) % RUNS;
		i2s.count--;
		i2s.sent--;
		smlm_zephyr_i2s_sent();
	}
}

/* ---- the transmitter ----------------------------------------------------- */

/* 160 MHz / (39 + 1/16) / 8 is 512 kHz, 32 bits for each of 16,000 frames a second. */
static void
set_form(void)
{
	static const hal_utils_clk_div_t divisor = { .integer = 39, .denominator = 16,
		.numerator = 1 };
	enum { CLOCKS_A_BIT = 8 };

	i2s_ll_tx_enable_clock(unit);
	i2s_ll_tx_clk_set_src(unit, I2S_CLK_SRC_PLL_160M);
	i2s_ll_tx_set_mclk(unit, &divisor);
	i2s_ll_tx_set_bck_div_num(unit, CLOCKS_A_BIT);
	i2s_ll_tx_set_slave_mod(unit, false);
	i2s_ll_tx_enable_std(unit);
	i2s_ll_tx_set_sample_bit(unit, BITS, BITS);
	i2s_ll_tx_set_half_sample_bit(unit, BITS);
	i2s_ll_tx_set_ws_width(unit, BITS);
	i2s_ll_tx_set_ws_idle_pol(unit, false);
	i2s_ll_tx_enable_msb_shift(unit, true);
	i2s_ll_tx_enable_left_align(unit, true);
	i2s_ll_tx_enable_big_endian(unit, false);
	i2s_ll_tx_set_bit_order(unit, false);
	i2s_ll_tx_set_pcm_type(unit, I2S_PCM_DISABLE);
	i2s_ll_tx_enable_mono_mode(unit, false);
	i2s_ll_tx_set_chan_num(unit, SLOTS);
	i2s_ll_tx_set_active_chan_mask(unit, (1 << SLOTS) - 1);
	i2s_ll_tx_set_skip_mask(unit, false);
	unit->tx_conf.tx_stop_en = 1;
}

static int
transmitter_ready(void)
{
	const uint32_t before = irq_lock();

	/* The registers of the clocks and of the resets are every unit's. */
	i2s_ll_enable_bus_clock(UNIT, true);
	i2s_ll_reset_register(UNIT);
	i2s_ll_enable_core_clock(unit, true);
	irq_unlock(before);
	set_form();
	for (uint32_t i = 0; i < RUNS; i++) {
		ring[i][BODY] = (dma_descriptor_t){ .dw0 = { .size = BODY_BYTES,
			.length = BODY_BYTES, .owner = DMA_DESCRIPTOR_BUFFER_OWNER_CPU },
			.next = &ring[i][TAIL] };
		ring[i][TAIL] = (dma_descriptor_t){ .dw0 = { .size = TAIL_BYTES,
			.length = TAIL_BYTES, .suc_eof = true,
			.owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA },
			.next = &ring[(i + 1) % RUNS][BODY] };
	}
	halt();
	gdma_ll_tx_connect_to_periph(dma, CHANNEL, SOC_GDMA_TRIG_PERIPH_I2S0);
	gdma_ll_tx_enable_owner_check(dma, CHANNEL, true);
	gdma_ll_tx_enable_auto_write_back(dma, CHANNEL, false);
	gdma_ll_tx_set_eof_mode(dma, CHANNEL, 0);
	gdma_ll_tx_enable_interrupt(dma, CHANNEL, ENDED | HALTED, true);
	if (esp_intr_alloc(INTERRUPT, ESP_INTR_FLAG_LEVEL1, handler, NULL,
	    NULL) != 0)
		k_panic();
	return (0);
}

SYS_INIT(transmitter_ready, APPLICATION, 1);

void
smlm_zephyr_i2s_open(uint32_t clock, uint32_t word, uint32_t data)
{
	i2s.clock = clock;
	i2s.word = word;
	i2s.data = data;
	i2s.taken = false;
	smlm_zephyr_pin_release(clock);
	smlm_zephyr_pin_release(word);
	smlm_zephyr_pin_release(data);
}

bool
smlm_zephyr_i2s_stopped(void)
{
	return (!i2s.running || has_halted());
}

/* What the queues still hold of an earlier sound goes, and the clocks begin with the run. */
static void
begin(dma_descriptor_t run[PIECES])
{
	rest();
	i2s_ll_tx_stop(unit);
	i2s_ll_tx_reset(unit);
	i2s_ll_tx_reset_fifo(unit);
	gdma_ll_tx_set_desc_addr(dma, CHANNEL, (uint32_t)(uintptr_t)&run[BODY]);
	gdma_ll_tx_start(dma, CHANNEL);
	connect();
	i2s_ll_tx_start(unit);
	i2s.running = true;
}

void
smlm_zephyr_i2s_send(const uint32_t frames[])
{
	dma_descriptor_t *const run = ring[(i2s.first + i2s.count) % RUNS];
	const bool anew = smlm_zephyr_i2s_stopped();

	if (anew)
		halt();
	give_run(run, (const uint8_t *)frames);
	i2s.count++;
	if (anew)
		begin(run);
}

/* Where no run was sent since the open nothing runs, and the unit may not have its clock yet. */
void
smlm_zephyr_i2s_stop(void)
{
	if (!i2s.taken)
		return;
	rest();
	i2s_ll_tx_stop(unit);
	halt();
}

uint32_t
smlm_zephyr_i2s_lock(void)
{
	return (irq_lock());
}

void
smlm_zephyr_i2s_unlock(uint32_t before)
{
	irq_unlock(before);
}
