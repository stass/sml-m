/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The ESP32-S3's controller of spi_model.h, with its DMA, behind the functions of
 * fake_esp32s3_spi.h.  The last bytes of a reply are in memory some time behind the end of
 * the wire, and only then does the DMA tell of them.
 *
 * What a cut is, the maker leaves open, so the cuts of each way take turns.  Out, the clock
 * stops for good, and at the next one it runs to the count and the end is told.  In, the
 * controller tells of the loss and the DMA never of its end, with bytes that may still land,
 * and at the next one the DMA counts a byte less and nothing else tells.
 */

#include <stdlib.h>
#include <string.h>

#include "fake_esp32s3_spi.h"
#include "smlm_zephyr.h"
#include "spi_model.h"

/* From the end of the wire to the last bytes in memory, and how many those are at most. */
enum { ARRIVES_US = 3, LATE_BYTES = 16 };
enum { DONE = 1, CORE_HZ = 80000000 };

typedef struct pad {
	bool		driven, high, pulled_up;
	bool		always;		/* driven, whatever the controller does */
	uint32_t	signal;		/* what it shows */
} pad_t;

spi_dev_t GPSPI2;
gdma_dev_t GDMA;
gpio_dev_t GPIO;

static struct {
	void		(*isr)(void *);
	pad_t		 pads[FAKE_PADS];
	uint32_t	 in;		/* the pad that the controller hears */
	bool		 moving;	/* a transfer is on the wire */
	size_t		 moved, count;	/* bytes of it */
	bool		 short_of;	/* the DMA fails some of them */
	bool		 stalled;	/* the clock has stopped for good */
	bool		 untold;	/* the DMA does not tell of the end */
	bool		 ended;		/* and no handler has taken it */
	size_t		 landing;	/* bytes on their way to memory */
	uint32_t	 lands_us;	/* until they are there */
	uint8_t		 late[LATE_BYTES];
} model;

/* The cuts of each way, over every reset. */
static uint32_t cuts_out, cuts_in;

/* ---- between the model of every chip and this one ---- */

static void
serve(void)
{
	model.isr(NULL);
}

void
spi_controller_reset(void)
{
	memset(&model, 0, sizeof(model));
	memset(&GPSPI2, 0xff, sizeof(GPSPI2));
	memset(&GDMA, 0, sizeof(GDMA));
	for (uint32_t i = 0; i < FAKE_PADS; i++)
		model.pads[i].signal = SIG_GPIO_OUT_IDX;
	spi_model_require(fake_spi_init() == 0, "it is not ready");
	spi_model_require(GPSPI2.active && GPSPI2.master && GPSPI2.both_ways &&
	    !GPSPI2.has_select && !GPSPI2.rests_high && GPSPI2.interrupts && GDMA.active &&
	    GDMA.out.connected && GDMA.in.connected, "it is not ready for a transfer");
}

bool
spi_controller_asks(void)
{
	return ((GPSPI2.interrupts && (GPSPI2.told & DONE) != 0) ||
	    (GPSPI2.error_interrupts & GPSPI2.errors) != 0);
}

/* A transfer is on the wire, or the DMA has still a room to write into. */
bool
spi_controller_is_on(void)
{
	return (model.moving || model.landing > 0);
}

/* The piece of memory of a way.  An address has 32 bits there, and this host's may have more. */
static dma_descriptor_t *
piece_of(const fake_way_t *way)
{
	const uintptr_t above = (uintptr_t)&GDMA & ~(uintptr_t)UINT32_MAX;

	return ((dma_descriptor_t *)(above | way->address));
}

static void
land(void)
{
	dma_descriptor_t *const piece = piece_of(&GDMA.in);

	memcpy((uint8_t *)piece->buffer + model.count - model.landing, model.late,
	    model.landing);
	model.landing = 0;
	piece->dw0.length = (uint32_t)(model.count - (model.short_of ? 1 : 0)) & 0xfff;
	GDMA.told |= GDMA_LL_EVENT_RX_SUC_EOF;
}

void
spi_controller_waited(uint32_t us)
{
	if (model.landing == 0 || model.moving || model.untold)
		return;
	model.lands_us = us < model.lands_us ? model.lands_us - us : 0;
	if (model.lands_us == 0)
		land();
}

uint32_t
spi_model_clock(uint32_t rate)
{
	uint32_t best = 0;

	for (uint32_t before = 1; before <= 16; before++)
		for (uint32_t count = 2; count <= 64; count++) {
			const uint32_t made = CORE_HZ / (before * count);

			if ((uint64_t)rate * before * count >= CORE_HZ && made > best)
				best = made;
		}
	return (best);
}

/* ---- the pads ---- */

static uint32_t
pad_of(uint32_t signal)
{
	uint32_t pad = 0;

	while (pad < FAKE_PADS && model.pads[pad].signal != signal)
		pad++;
	spi_model_require(pad < FAKE_PADS && model.pads[pad].driven && model.pads[pad].always,
	    "a line of the bus that no pad drives");
	return (pad);
}

/* The lines of the bus move as their pads are taken, so no select may float then. */
void
spi_controller_pad(uint32_t pin, bool high)
{
	spi_model_require(pin < FAKE_PADS && smlm_spi_wire_rests(spi_model.wire),
	    "the bus's pads are taken before every select is high");
	model.pads[pin] = (pad_t){ .driven = true, .high = high, .signal = SIG_GPIO_OUT_IDX };
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	spi_model_require(pin < FAKE_PADS && !down, "a pad's pull");
	model.pads[pin] = (pad_t){ .pulled_up = up, .signal = SIG_GPIO_OUT_IDX };
}

void
gpio_ll_set_output_enable_ctrl(gpio_dev_t *gpio, uint8_t pad, bool by_peripheral,
    bool inverted)
{
	(void)gpio;
	spi_model_require(!inverted, "an output that is let go");
	model.pads[pad].always = !by_peripheral;
}

void
gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad, uint32_t signal,
    bool inverted)
{
	(void)gpio;
	spi_model_require(!inverted && !model.moving, "a pad's signal");
	model.pads[pad].signal = signal;
}

void
gpio_ll_set_input_signal_matrix_source(gpio_dev_t *gpio, uint32_t signal, uint32_t pad,
    bool inverted)
{
	(void)gpio;
	spi_model_require(signal == FSPIQ_IN_IDX && !inverted && model.pads[pad].pulled_up &&
	    !model.pads[pad].driven, "the pad that it hears");
	model.in = pad;
	spi_model.told.claimed = pad_of(FSPICLK_OUT_IDX) != pad_of(FSPID_OUT_IDX);
}

/* ---- the kernel ---- */

int
esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg, void *handle)
{
	(void)arg;
	(void)handle;
	spi_model_require(source == FAKE_SOURCE && flags == ESP_INTR_FLAG_LEVEL1,
	    "another interrupt");
	model.isr = handler;
	spi_model.isr = serve;
	spi_model.allowed = true;
	return (0);
}

void
k_panic(void)
{
	spi_model_require(false, "a panic");
	abort();
}

void
barrier_dmem_fence_full(void)
{
}

/* ---- the controller ---- */

/* Each setting waits for the next update, and none is made under a transfer. */
static void
set(spi_dev_t *spi)
{
	spi_model_require(!model.moving, "a setting under a transfer");
	spi->updated = false;
}

void
spi_ll_enable_bus_clock(spi_host_device_t host, bool enable)
{
	spi_model_require(host == SPI2_HOST && spi_model.masked, "the clocks' one register");
	GPSPI2.bus_clock = enable;
}

void
spi_ll_reset_register(spi_host_device_t host)
{
	spi_model_require(host == SPI2_HOST && GPSPI2.bus_clock == true && spi_model.masked,
	    "a reset without a clock");
	memset(&GPSPI2, 0, sizeof(GPSPI2));
	model.moving = false;
	model.stalled = false;
	GPSPI2.bus_clock = true;
	GPSPI2.has_select = true;
	GPSPI2.rests_high = true;
	GPSPI2.user1.mst_wfull_err_end_en = 1;
	GPSPI2.user2.mst_rempty_err_end_en = 1;
}

void
spi_ll_enable_clock(spi_host_device_t host, bool enable)
{
	(void)host;
	GPSPI2.active = enable;
}

void
spi_ll_master_init(spi_dev_t *spi)
{
	set(spi);
	spi->master = true;
}

void
spi_ll_master_select_cs(spi_dev_t *spi, int select)
{
	set(spi);
	spi->has_select = select >= 0;
}

void
spi_ll_set_half_duplex(spi_dev_t *spi, bool half)
{
	set(spi);
	spi->both_ways = !half;
}

void
spi_ll_set_data_pin_idle_level(spi_dev_t *spi, bool level)
{
	set(spi);
	spi->rests_high = level;
}

void
spi_ll_master_set_clock_by_reg(spi_dev_t *spi, const spi_ll_clock_val_t *value)
{
	set(spi);
	spi->clock.val = *value;
	spi_model_require(spi->clock.clkcnt_n > 0 && spi->clock.clkcnt_l == spi->clock.clkcnt_n &&
	    spi->clock.clkcnt_h == (spi->clock.clkcnt_n + 1) / 2 - 1 &&
	    spi->clock.clk_equ_sysclk == 0, "a clock that is not high for half of its period");
}

void
spi_ll_master_set_mode(spi_dev_t *spi, uint8_t mode)
{
	set(spi);
	spi->mode = mode;
}

static uint32_t
divisor_of(const spi_dev_t *spi)
{
	return ((spi->clock.clkdiv_pre + 1) * (spi->clock.clkcnt_n + 1));
}

void
spi_ll_apply_config(spi_dev_t *spi)
{
	const uint32_t rate = CORE_HZ / divisor_of(spi);

	spi->updated = true;
	spi->fed = (!spi->out_by_dma || GDMA.out.started) &&
	    (!spi->in_by_dma || GDMA.in.started);
	/* The clock's line takes the mode's level here. */
	if (rate != spi_model.wire->rate || spi->mode != spi_model.wire->mode)
		smlm_spi_wire_clock(spi_model.wire, rate, spi->mode);
}

void
spi_ll_enable_int(spi_dev_t *spi)
{
	spi->interrupts = true;
}

void
spi_ll_set_int_stat(spi_dev_t *spi)
{
	spi->told |= DONE;
}

void
spi_ll_clear_int_stat(spi_dev_t *spi)
{
	spi->told &= ~(uint32_t)DONE;
	model.ended = false;
}

bool
spi_ll_usr_is_done(spi_dev_t *spi)
{
	return ((spi->told & DONE) != 0);
}

void
spi_ll_enable_intr(spi_dev_t *spi, spi_ll_intr_t which)
{
	spi->error_interrupts |= (uint32_t)which;
}

void
spi_ll_disable_intr(spi_dev_t *spi, spi_ll_intr_t which)
{
	spi->error_interrupts &= ~(uint32_t)which;
}

void
spi_ll_write_buffer(spi_dev_t *spi, const uint8_t *bytes, size_t bits)
{
	set(spi);
	spi->zeroed = bits == 512;
	for (size_t i = 0; i < bits / 8; i++)
		spi->zeroed &= bytes[i] == 0;
}

void
spi_ll_clear_intr(spi_dev_t *spi, spi_ll_intr_t which)
{
	spi->errors &= ~(uint32_t)which;
}

bool
spi_ll_get_intr(spi_dev_t *spi, spi_ll_intr_t which)
{
	return ((spi->errors & (uint32_t)which) != 0);
}

/* The three queues are cleared before each transfer, which is told of once and as one here. */
void
spi_ll_dma_tx_fifo_reset(spi_dev_t *spi)
{
	set(spi);
	spi->stale = false;
}

void
spi_ll_dma_rx_fifo_reset(spi_dev_t *spi)
{
	set(spi);
}

void
spi_ll_cpu_tx_fifo_reset(spi_dev_t *spi)
{
	set(spi);
}

void
spi_ll_dma_tx_enable(spi_dev_t *spi, bool enable)
{
	set(spi);
	spi_model_require(!enable || (GDMA.out.clean && !spi->stale),
	    "bytes of an earlier transfer go out");
	spi->out_by_dma = enable;
}

void
spi_ll_dma_rx_enable(spi_dev_t *spi, bool enable)
{
	set(spi);
	spi->in_by_dma = enable;
}

void
spi_ll_enable_mosi(spi_dev_t *spi, int enable)
{
	set(spi);
	spi->out = enable != 0;
}

void
spi_ll_enable_miso(spi_dev_t *spi, int enable)
{
	set(spi);
	spi->in = enable != 0;
}

void
spi_ll_set_mosi_bitlen(spi_dev_t *spi, size_t bits)
{
	set(spi);
	spi->bits = (uint32_t)bits;
}

/* The DMA has a piece of just the transfer's bytes for the way that it moves. */
static void
require_piece(fake_way_t *way, bool is_moved)
{
	const dma_descriptor_t *piece;

	spi_model_require(way->started == is_moved, "a way of the DMA without its transfer");
	if (!is_moved)
		return;
	piece = piece_of(way);
	spi_model_require(way->clean && piece->next == NULL && piece->dw0.owner == 1 &&
	    piece->dw0.size == model.count, "the DMA's piece is another than the transfer");
	way->started = false;
	way->clean = false;
}

void
spi_ll_user_start(spi_dev_t *spi)
{
	spi_model_require(!model.moving && spi->updated && !spi->stale && spi->bits % 8 == 0 &&
	    spi->bits > 0 && spi->bits <= 1 << 18 && (spi->told & DONE) == 0 &&
	    spi->errors == 0, "a start of a transfer that is not ready");
	spi_model_require(spi->user1.mst_wfull_err_end_en == 0 &&
	    spi->user2.mst_rempty_err_end_en == 0, "an error may end a transfer untold");
	spi_model_require(spi->out_by_dma == ((spi->error_interrupts &
	    SPI_LL_INTR_OUT_EMPTY) != 0) || spi->error_interrupts == 0,
	    "the error of a move out may end a reply");
	spi_model_require(spi->fed, "the clock begins before the DMA has had its time");
	spi_model_require(spi->out_by_dma || spi->zeroed, "what goes out is not zeros");
	spi->zeroed = false;
	model.count = spi->bits / 8;
	model.moved = 0;
	model.short_of = false;
	model.untold = false;
	model.landing = 0;
	model.moving = true;
	require_piece(&GDMA.out, spi->out_by_dma);
	require_piece(&GDMA.in, spi->in_by_dma);
	spi_model_require(!spi->out_by_dma || (piece_of(&GDMA.out)->dw0.suc_eof == 1 &&
	    piece_of(&GDMA.out)->dw0.length == model.count), "the DMA's piece is not filled");
	spi_model_require(!spi->in_by_dma || (spi->in && GDMA.told == 0),
	    "a reply that goes nowhere, or that is told of already");
	if (spi->out_by_dma)
		spi_model.told.sent_from = piece_of(&GDMA.out)->buffer;
	if (spi->in_by_dma)
		spi_model.told.received_into = piece_of(&GDMA.in)->buffer;
	(void)pad_of(FSPICLK_OUT_IDX);
	(void)pad_of(FSPID_OUT_IDX);
}

/* ---- the DMA controller ---- */

void
gdma_ll_enable_bus_clock(int group, bool enable)
{
	spi_model_require(group == 0 && spi_model.masked, "the clocks' one register");
	GDMA.bus_clock = enable;
}

void
gdma_ll_reset_register(int group)
{
	spi_model_require(group == 0 && GDMA.bus_clock && spi_model.masked,
	    "a reset without a clock");
}

void
gdma_ll_force_enable_reg_clock(gdma_dev_t *gdma, bool enable)
{
	gdma->active = enable;
}

void
gdma_ll_tx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral)
{
	gdma->out.connected = channel == 0 && peripheral == SOC_GDMA_TRIG_PERIPH_SPI2;
}

void
gdma_ll_rx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral)
{
	gdma->in.connected = channel == 0 && peripheral == SOC_GDMA_TRIG_PERIPH_SPI2;
}

static void
clean(fake_way_t *way)
{
	spi_model_require(!model.moving, "a channel is reset under a transfer");
	way->clean = true;
	way->started = false;
}

void
gdma_ll_tx_reset_channel(gdma_dev_t *gdma, uint32_t channel)
{
	(void)channel;
	clean(&gdma->out);
}

void
gdma_ll_rx_reset_channel(gdma_dev_t *gdma, uint32_t channel)
{
	(void)channel;
	clean(&gdma->in);
	model.landing = 0;
}

void
gdma_ll_tx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address)
{
	(void)channel;
	gdma->out.address = address;
}

void
gdma_ll_rx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address)
{
	(void)channel;
	gdma->in.address = address;
}

void
gdma_ll_tx_start(gdma_dev_t *gdma, uint32_t channel)
{
	(void)channel;
	gdma->out.started = true;
}

void
gdma_ll_rx_start(gdma_dev_t *gdma, uint32_t channel)
{
	(void)channel;
	gdma->in.started = true;
}

uint32_t
gdma_ll_rx_get_interrupt_status(gdma_dev_t *gdma, uint32_t channel, bool raw)
{
	(void)channel;
	spi_model_require(raw, "the masked status of an interrupt that is not enabled");
	return (gdma->told);
}

void
gdma_ll_rx_clear_interrupt_status(gdma_dev_t *gdma, uint32_t channel, uint32_t mask)
{
	(void)channel;
	gdma->told &= ~mask;
}

/* ---- the wire ---- */

static void
end(void)
{
	GPSPI2.told |= DONE;
	GPSPI2.stale = true;
	model.moving = false;
	model.ended = true;
	model.lands_us = ARRIVES_US;
	if (!model.short_of)
		return;
	model.untold = GPSPI2.in_by_dma && cuts_in++ % 2 == 0;
	if (model.untold)
		GPSPI2.errors |= SPI_LL_INTR_IN_FULL;
	else if (!GPSPI2.in_by_dma)
		GPSPI2.errors |= SPI_LL_INTR_OUT_EMPTY;
}

/* A byte that comes in is in memory at once but for the last, which wait for the DMA. */
static void
take(uint8_t came)
{
	const size_t late = model.count < LATE_BYTES ? model.count : LATE_BYTES;

	if (model.moved < model.count - late) {
		((uint8_t *)piece_of(&GDMA.in)->buffer)[model.moved] = came;
		return;
	}
	model.late[model.moved - (model.count - late)] = came;
	model.landing = late;
}

/* The end is told as the last clock ends.  Ones go out where the controller sends nothing. */
bool
spi_model_byte(void)
{
	const uint64_t clock = divisor_of(&GPSPI2) * UINT64_C(1000000000) / CORE_HZ;
	const uint64_t begins = spi_model.now > spi_model.free ? spi_model.now : spi_model.free;
	uint8_t sent = GPSPI2.out ? 0 : 0xff, came;

	if (!model.moving || model.stalled)
		return (false);
	if (GPSPI2.out_by_dma)
		sent = ((const uint8_t *)piece_of(&GDMA.out)->buffer)[model.moved];
	spi_model.free = begins + 8 * clock;
	came = smlm_spi_wire_byte(spi_model.wire, sent, begins, spi_model.free);
	if (spi_model.looped)
		came = sent;
	if (GPSPI2.in_by_dma)
		take(came);
	model.moved++;
	spi_model.now = spi_model.free;
	if (model.moved == model.count)
		end();
	return (true);
}

bool
spi_model_cut(void)
{
	if (model.moving && GPSPI2.out_by_dma && cuts_out++ % 2 == 0) {
		model.stalled = true;
		GPSPI2.errors |= SPI_LL_INTR_OUT_EMPTY;
		return (true);
	}
	if (model.moving) {
		model.short_of = true;
		while (spi_model_byte())
			;
		return (true);
	}
	if (!model.ended)
		return (false);
	model.short_of = true;
	end();
	return (true);
}
