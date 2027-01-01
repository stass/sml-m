/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hardware of esp32s3_i2s_model.h, behind the functions of fake_esp32s3_i2s.h.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp32s3_i2s_model.h"
#include "fake_esp32s3_i2s.h"
#include "smlm_zephyr.h"

enum { CHANNEL = 1, TOLD_MOST = GDMA_LL_EVENT_TX_EOF | GDMA_LL_EVENT_TX_DESC_ERROR };
/* The amplifier plays 7.5 ms behind the first clock at the latest. */
enum { WAKES_FRAMES = 120, FRAME_BYTES = 4 };

/* A piece as the DMA read it. */
typedef struct piece {
	dma_descriptor_t	*at;
	const uint8_t		*bytes;
	uint32_t		 count;
	bool			 ends;
	dma_descriptor_t	*next;
} piece_t;

i2s_model_t i2s_model;
i2s_dev_t I2S0;
gdma_dev_t GDMA;
gpio_dev_t GPIO;

const uint32_t smlm_zephyr_tick_hz = 16000;

static struct {
	void		(*isr)(void *);
	struct {
		bool		driven, always;
		uint32_t	signal;
	}		 pads[FAKE_PADS];
	bool		 looks_ahead;
	uint32_t	 queues;		/* bytes that they hold together */

	bool		 on;			/* the DMA reads, or is to */
	piece_t		 piece, ahead;
	uint32_t	 taken;			/* bytes of the piece */
	uint8_t		 was[4096];		/* the piece as the DMA began it */

	uint8_t		 queue[I2S_MODEL_MOST_QUEUES];
	uint32_t	 queued;
	uint32_t	 clocked;		/* frames since the clocks began */
	uint32_t	 starts;		/* of the DMA, within this frame */
	uint32_t	 last;			/* frame that went out */
} model;

void
i2s_model_fail(const char *what)
{
	printf("FAIL the hardware, frame %u, sent %u: %s\n", (unsigned)i2s_model.now,
	    i2s_model.count, what);
	exit(EXIT_FAILURE);
}

static void
require(bool holds, const char *what)
{
	if (!holds)
		i2s_model_fail(what);
}

/* ---- the DMA ---- */

static void
tell(uint32_t what)
{
	GDMA.told |= what;
}

/* Reads a descriptor, or halts at one that is the processor's. */
static bool
read_piece(piece_t *piece, dma_descriptor_t *at)
{
	if (GDMA.checks_owner && at->dw0.owner != DMA_DESCRIPTOR_BUFFER_OWNER_DMA) {
		model.on = false;
		tell(GDMA_LL_EVENT_TX_DESC_ERROR);
		return (false);
	}
	*piece = (piece_t){ .at = at, .bytes = at->buffer, .count = at->dw0.length,
	    .ends = at->dw0.suc_eof, .next = at->next };
	require(piece->count > 0 && piece->count <= at->dw0.size, "a piece without bytes");
	require(piece->bytes >= i2s_model.from &&
	    piece->bytes + piece->count <= i2s_model.to, "the DMA reads another's memory");
	return (true);
}

static bool
begin_piece(void)
{
	if (model.looks_ahead)
		model.piece = model.ahead;
	else if (!read_piece(&model.piece, model.piece.next))
		return (false);
	model.taken = 0;
	memcpy(model.was, model.piece.bytes, model.piece.count);
	return (!model.looks_ahead || read_piece(&model.ahead, model.piece.next));
}

static void
fill_queues(void)
{
	while (model.on && model.queued + FRAME_BYTES <= model.queues) {
		if (model.taken == model.piece.count && !begin_piece())
			return;
		require(memcmp(model.piece.bytes + model.taken, model.was + model.taken,
		    FRAME_BYTES) == 0, "a run written as the DMA reads it");
		memcpy(model.queue + model.queued, model.piece.bytes + model.taken, FRAME_BYTES);
		model.queued += FRAME_BYTES;
		model.taken += FRAME_BYTES;
		if (model.taken == model.piece.count && model.piece.ends) {
			GDMA.ended = (uint32_t)(uintptr_t)model.piece.at;
			tell(GDMA_LL_EVENT_TX_EOF);
		}
	}
}

/* ---- the unit and the amplifier ---- */

static void
hear(uint32_t frame)
{
	require(i2s_model.count < I2S_MODEL_HEARD, "a sound without an end");
	require((frame & 0xffff) == frame >> 16, "two channels that differ");
	require(model.clocked >= WAKES_FRAMES || frame == 0, "a sound as the amplifier wakes");
	if (model.clocked++ == 0)
		i2s_model.begun++;
	i2s_model.heard[i2s_model.count++] = frame;
	model.last = frame;
}

void
i2s_model_frame(void)
{
	uint32_t frame;

	i2s_model.now++;
	model.starts = 0;
	fill_queues();
	if (!I2S0.started) {
		model.clocked = 0;
		return;
	}
	if (model.queued > 0) {
		memcpy(&frame, model.queue, FRAME_BYTES);
		model.queued -= FRAME_BYTES;
		memmove(model.queue, model.queue + FRAME_BYTES, model.queued);
		hear(frame);
	} else if (I2S0.tx_conf.tx_stop_en != 0) {
		model.clocked = 0;
	} else {
		hear(model.last);
	}
	fill_queues();
}

bool
i2s_model_serve(void)
{
	if (i2s_model.masked || (GDMA.told & GDMA.enabled) == 0)
		return (false);
	model.isr(NULL);
	return (true);
}

bool
i2s_model_reads(void)
{
	return (model.on);
}

bool
i2s_model_clocks(void)
{
	return (I2S0.started && (model.queued > 0 || I2S0.tx_conf.tx_stop_en == 0));
}

static void
drop_queues(void)
{
	static const uint8_t zeros[FRAME_BYTES];

	for (uint32_t i = 0; i < model.queued; i += FRAME_BYTES)
		i2s_model.dropped += memcmp(model.queue + i, zeros, FRAME_BYTES) != 0;
	model.queued = 0;
}

/* ---- the chip's start, and the kernel ---- */

void
i2s_model_reset(bool looks_ahead, uint32_t queues, const void *memory, size_t bytes)
{
	memset(&i2s_model, 0, sizeof(i2s_model));
	memset(&model, 0, sizeof(model));
	memset(&I2S0, 0, sizeof(I2S0));
	memset(&GDMA, 0, sizeof(GDMA));
	require(queues >= I2S_MODEL_LEAST_QUEUES && queues <= I2S_MODEL_MOST_QUEUES,
	    "queues of another size");
	model.looks_ahead = looks_ahead;
	model.queues = queues;
	for (uint32_t i = 0; i < FAKE_PADS; i++)
		model.pads[i].signal = SIG_GPIO_OUT_IDX;
	i2s_model.from = memory;
	i2s_model.to = i2s_model.from + bytes;
	require(fake_i2s_init() == 0, "it is not ready");
	require(model.isr != NULL && GDMA.enabled == TOLD_MOST && GDMA.checks_owner &&
	    !GDMA.writes_back && !GDMA.eof_as_popped &&
	    GDMA.peripheral == SOC_GDMA_TRIG_PERIPH_I2S0, "the DMA is not ready");
}

int
esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg, void *handle)
{
	(void)arg;
	(void)handle;
	require(source == FAKE_SOURCE_OUT_1 && flags == ESP_INTR_FLAG_LEVEL1,
	    "another interrupt");
	model.isr = handler;
	return (0);
}

void
k_panic(void)
{
	i2s_model_fail("a panic");
}

uint32_t
irq_lock(void)
{
	const uint32_t before = i2s_model.masked;

	i2s_model.masked = true;
	return (before);
}

void
irq_unlock(uint32_t before)
{
	i2s_model.masked = before != 0;
}

uint64_t
smlm_zephyr_now(void)
{
	return (i2s_model.now);
}

/* ---- the pads ---- */

static uint32_t
pad_of(uint32_t signal)
{
	for (uint32_t pad = 0; pad < FAKE_PADS; pad++)
		if (model.pads[pad].signal == signal && model.pads[pad].driven &&
		    model.pads[pad].always)
			return (pad);
	return (FAKE_PADS);
}

/* The bit clock without the word clock gives a large level that stands. */
static void
require_clocks(void)
{
	require(pad_of(I2S0O_BCK_OUT_IDX) == FAKE_PADS ||
	    pad_of(I2S0O_WS_OUT_IDX) < FAKE_PADS, "the bit clock without the word clock");
}

i2s_pad_t
i2s_model_pad(uint32_t pad)
{
	return (!model.pads[pad].driven ? I2S_PAD_FLOATS :
	    model.pads[pad].signal == SIG_GPIO_OUT_IDX ? I2S_PAD_LOW : I2S_PAD_SIGNAL);
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	require(pin < FAKE_PADS && !high, "a pad that is driven high");
	model.pads[pin].driven = true;
	model.pads[pin].always = false;
	model.pads[pin].signal = SIG_GPIO_OUT_IDX;
}

void
smlm_zephyr_pin_release(uint32_t pin)
{
	require(pin < FAKE_PADS, "a pad that is none");
	model.pads[pin].driven = false;
	model.pads[pin].signal = SIG_GPIO_OUT_IDX;
}

void
gpio_ll_set_output_enable_ctrl(gpio_dev_t *gpio, uint8_t pad, bool by_peripheral,
    bool inverted)
{
	(void)gpio;
	require(!inverted, "an output that is let go");
	model.pads[pad].always = !by_peripheral;
}

void
gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad, uint32_t signal,
    bool inverted)
{
	(void)gpio;
	require(!inverted, "a signal upside down");
	model.pads[pad].signal = signal;
	require_clocks();
}

/* ---- the functions of the unit ---- */

void	i2s_ll_tx_enable_clock(i2s_dev_t *unit)		{ unit->clock = true; }
void	i2s_ll_tx_clk_set_src(i2s_dev_t *unit, int s)	{ unit->source = s; }
void	i2s_ll_tx_set_slave_mod(i2s_dev_t *unit, bool on)	{ unit->slave = on; }
void	i2s_ll_tx_enable_std(i2s_dev_t *unit)		{ unit->standard = true; }
void	i2s_ll_tx_set_bck_div_num(i2s_dev_t *unit, uint32_t n)	{ unit->clocks_a_bit = n; }
void	i2s_ll_tx_set_half_sample_bit(i2s_dev_t *unit, int n)
	    { unit->half_bits = (uint32_t)n; }
void	i2s_ll_tx_set_ws_width(i2s_dev_t *unit, int n)	{ unit->word_bits = (uint32_t)n; }
void	i2s_ll_tx_set_ws_idle_pol(i2s_dev_t *unit, bool on)	{ unit->word_rests_high = on; }
void	i2s_ll_tx_enable_msb_shift(i2s_dev_t *unit, bool on)	{ unit->shifted = on; }
void	i2s_ll_tx_enable_left_align(i2s_dev_t *unit, bool on)	{ unit->left = on; }
void	i2s_ll_tx_enable_big_endian(i2s_dev_t *unit, bool on)	{ unit->big_endian = on; }
void	i2s_ll_tx_set_bit_order(i2s_dev_t *unit, bool on)	{ unit->lsb_first = on; }
void	i2s_ll_tx_set_pcm_type(i2s_dev_t *unit, int type)	{ unit->packed = type != 0; }
void	i2s_ll_tx_enable_mono_mode(i2s_dev_t *unit, bool on)	{ unit->mono = on; }
void	i2s_ll_tx_set_chan_num(i2s_dev_t *unit, int n)	{ unit->channels = (uint32_t)n; }
void	i2s_ll_tx_set_active_chan_mask(i2s_dev_t *unit, uint32_t n)	{ unit->mask = n; }
void	i2s_ll_tx_set_skip_mask(i2s_dev_t *unit, bool on)	{ unit->skips = on; }

void
i2s_ll_enable_bus_clock(int id, bool enable)
{
	require(id == 0 && i2s_model.masked, "the clocks' one register");
	I2S0.bus_clock = enable;
}

/* What the reset leaves is none of what the unit is to be. */
void
i2s_ll_reset_register(int id)
{
	require(id == 0 && I2S0.bus_clock && i2s_model.masked, "a reset without a clock");
	I2S0 = (i2s_dev_t){ .bus_clock = true, .slave = true, .mono = true, .packed = true,
	    .skips = true, .big_endian = true, .word_rests_high = true, .lsb_first = true };
}

void
i2s_ll_enable_core_clock(i2s_dev_t *unit, bool enable)
{
	unit->core_clock = enable;
}

void
i2s_ll_tx_set_mclk(i2s_dev_t *unit, const hal_utils_clk_div_t *divisor)
{
	unit->divisor = *divisor;
}

void
i2s_ll_tx_set_sample_bit(i2s_dev_t *unit, uint8_t channel, int sample)
{
	unit->channel_bits = channel;
	unit->sample_bits = (uint32_t)sample;
}

void
i2s_ll_tx_reset(i2s_dev_t *unit)
{
	require(!unit->started, "a reset of a unit that works");
	unit->clean = true;
}

void
i2s_ll_tx_reset_fifo(i2s_dev_t *unit)
{
	require(!unit->started, "a reset of a unit that works");
	unit->clean_queue = true;
	drop_queues();
}

/* The frames that the unit makes: 16,000 a second, exactly. */
static bool
is_formed(const i2s_dev_t *unit)
{
	const uint64_t of_source = UINT64_C(1000000) * (uint64_t)unit->source *
	    unit->divisor.denominator;
	const uint64_t a_frame = (uint64_t)(unit->divisor.integer * unit->divisor.denominator +
	    unit->divisor.numerator) * unit->clocks_a_bit * 2 * unit->half_bits;

	return (unit->core_clock && unit->clock && of_source == a_frame * smlm_zephyr_tick_hz &&
	    unit->sample_bits == 16 && unit->channel_bits == 16 && unit->half_bits == 16 &&
	    unit->word_bits == 16 && unit->channels == 2 && unit->mask == 3 && !unit->slave &&
	    unit->standard && !unit->mono && !unit->skips && !unit->big_endian && unit->left &&
	    unit->shifted && !unit->word_rests_high && !unit->lsb_first && !unit->packed);
}

void
i2s_ll_tx_start(i2s_dev_t *unit)
{
	require(is_formed(unit), "frames of another form");
	require(unit->clean && unit->clean_queue, "a start with what an earlier one left");
	require(pad_of(I2S0O_BCK_OUT_IDX) < FAKE_PADS && pad_of(I2S0O_SD_OUT_IDX) < FAKE_PADS,
	    "clocks that no pad shows");
	unit->started = true;
	unit->clean = false;
	unit->clean_queue = false;
	model.clocked = 0;
}

void
i2s_ll_tx_stop(i2s_dev_t *unit)
{
	unit->started = false;
	model.clocked = 0;
}

/* ---- the functions of the DMA ---- */

static void
require_channel(uint32_t channel)
{
	require(channel == CHANNEL, "the channel of another");
}

void
gdma_ll_tx_reset_channel(gdma_dev_t *gdma, uint32_t channel)
{
	(void)gdma;
	require_channel(channel);
	model.on = false;
}

void
gdma_ll_tx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral)
{
	require_channel(channel);
	gdma->peripheral = peripheral;
}

void
gdma_ll_tx_enable_owner_check(gdma_dev_t *gdma, uint32_t channel, bool enable)
{
	require_channel(channel);
	gdma->checks_owner = enable;
}

void
gdma_ll_tx_enable_auto_write_back(gdma_dev_t *gdma, uint32_t channel, bool enable)
{
	require_channel(channel);
	gdma->writes_back = enable;
}

void
gdma_ll_tx_set_eof_mode(gdma_dev_t *gdma, uint32_t channel, uint32_t mode)
{
	require_channel(channel);
	gdma->eof_as_popped = mode != 0;
}

void
gdma_ll_tx_enable_interrupt(gdma_dev_t *gdma, uint32_t channel, uint32_t mask, bool enable)
{
	require_channel(channel);
	gdma->enabled = enable ? gdma->enabled | mask : gdma->enabled & ~mask;
}

uint32_t
gdma_ll_tx_get_interrupt_status(gdma_dev_t *gdma, uint32_t channel, bool raw)
{
	require_channel(channel);
	return (raw ? gdma->told : gdma->told & gdma->enabled);
}

void
gdma_ll_tx_clear_interrupt_status(gdma_dev_t *gdma, uint32_t channel, uint32_t mask)
{
	require_channel(channel);
	gdma->told &= ~mask;
}

uint32_t
gdma_ll_tx_get_eof_desc_addr(gdma_dev_t *gdma, uint32_t channel)
{
	require_channel(channel);
	return (gdma->ended);
}

void
gdma_ll_tx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address)
{
	require_channel(channel);
	gdma->address = address;
}

/* An address has 32 bits there, and this host's may have more. */
void
gdma_ll_tx_start(gdma_dev_t *gdma, uint32_t channel)
{
	const uintptr_t above = (uintptr_t)gdma & ~(uintptr_t)UINT32_MAX;
	piece_t *const first = model.looks_ahead ? &model.ahead : &model.piece;

	require_channel(channel);
	require(!model.on && gdma->told == 0, "a start of a channel that is not ready");
	require(model.starts++ < SMLM_ZEPHYR_I2S_RUNS, "a beginning that halts at once");
	model.on = true;
	model.piece = (piece_t){ .next = (dma_descriptor_t *)(above | gdma->address) };
	model.taken = 0;
	if (model.looks_ahead)
		(void)read_piece(first, model.piece.next);
	fill_queues();
}
