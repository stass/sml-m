/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The model of esp32s3_microphone_model.h. */

#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "esp32s3_microphone_model.h"
#include "fake_esp32s3_microphone.h"
#include "smlm_zephyr.h"

enum { PLACES = 4, NO_SIGNAL = -1 };
/* The pads of the converter, by its maker's table of pins. */
enum { MASTER = 48, WORD = 21, CLOCK = 47, DATA = 14, BUS_DATA = 18, BUS_CLOCK = 8 };
/* The times of a line in microseconds, as the bus at 100 kHz asks them. */
enum { LOW_US = 4, HIGH_US = 4 };

i2s_dev_t	I2S1;
gdma_dev_t	GDMA;
gpio_dev_t	GPIO;
const uint32_t	smlm_zephyr_tick_hz = 1000000;

typedef enum pad : uint8_t { AS_RESET, IS_INPUT, IS_LOW, IS_HIGH } pad_t;

static struct {
	const char	*fault;
	uint64_t	 now;
	uint32_t	 locks;
	void		(*handler)(void *);

	pad_t		 pads[FAKE_PADS];
	int		 signals[FAKE_PADS];
	bool		 has_input;		/* the unit's data is the pad's */

	bool		 looks_ahead;
	bool		 runs;			/* the channel was started */
	bool		 halted;
	bool		 next_is_marked;	/* as it was seen ahead */
	dma_descriptor_t *piece;
	uint32_t	 written;		/* bytes of the piece */
	int		 since_end;		/* bytes since the unit told of an end */
	uint32_t	 ends;			/* of which it told so far */
} chip;

static struct {
	uint8_t		registers[256];
	uint32_t	writes;
	bool		is_silent;
	uint32_t	holds;		/* clocks for which a part pulls the data down */
	bool		data, clock;	/* the lines as they are */
	bool		acknowledges;	/* pulls the data down */
	uint64_t	since;		/* of the clock's last edge */
	bool		listens;	/* behind a start */
	uint32_t	bits;		/* of the byte, by the clock's rises */
	uint8_t		bytes[3];
	uint32_t	count;
	bool		is_the_bus;	/* claimed by the chip's controller */
} part;

static void
fail(const char *what)
{
	if (chip.fault == NULL)
		chip.fault = what;
}

static void
must(bool condition, const char *what)
{
	if (!condition)
		fail(what);
}

const char *
microphone_model_fault(void)
{
	return (chip.fault);
}

void
microphone_model_begin(bool looks_ahead)
{
	void (*const handler)(void *) = chip.handler;

	memset(&chip, 0, sizeof(chip));
	memset(&part, 0, sizeof(part));
	for (uint32_t i = 0; i < FAKE_PADS; i++)
		chip.signals[i] = NO_SIGNAL;
	chip.handler = handler;
	chip.looks_ahead = looks_ahead;
	part.data = part.clock = true;
	memset(part.registers, 0xa5, sizeof(part.registers));
	I2S1 = (i2s_dev_t){ };
	GDMA = (gdma_dev_t){ };
}

/* ---- the kernel ----------------------------------------------------------- */

uint64_t
smlm_zephyr_now(void)
{
	return (chip.now++);
}

int
esp_intr_alloc(int source, int flags, void (*handler)(void *), void *arg, void *handle)
{
	must(source == FAKE_SOURCE_IN_1 && flags == ESP_INTR_FLAG_LEVEL1 && arg == NULL &&
	    handle == NULL, "another interrupt");
	chip.handler = handler;
	return (0);
}

void
k_panic(void)
{
	abort();
}

uint32_t
irq_lock(void)
{
	return (chip.locks++);
}

void
irq_unlock(uint32_t before)
{
	chip.locks = before;
}

bool
microphone_model_asks(void)
{
	return ((GDMA.told & GDMA.enabled) != 0);
}

void
microphone_model_interrupt(void)
{
	const uint32_t ends = chip.ends;

	must(chip.locks == 0, "a handler under the lock");
	chip.handler(NULL);
	must(chip.ends != ends || (GDMA.told & GDMA.enabled & GDMA_LL_EVENT_RX_SUC_EOF) == 0,
	    "an interrupt that stays");
}

/* ---- the lines of the bus, and the converter on them ----------------------- */

static bool
data_is_high(void)
{
	return (chip.pads[BUS_DATA] != IS_LOW && !part.acknowledges && part.holds == 0);
}

static void
take_byte(void)
{
	must(part.count < 3, "more than a register and its value");
	part.acknowledges = !part.is_silent && part.count < 3 &&
	    (part.count > 0 || part.bytes[0] == 0x40 << 1);
	part.listens = part.acknowledges;
	if (part.acknowledges && ++part.count == 3) {
		part.registers[part.bytes[1]] = part.bytes[2];
		part.writes++;
	}
}

static void
clock_rises(void)
{
	must(chip.now - part.since >= LOW_US, "a clock that is low too shortly");
	if (!part.listens)
		return;
	if (part.bits < 8 && part.count < 3)
		part.bytes[part.count] = (uint8_t)(part.bytes[part.count] << 1 |
		    (data_is_high() ? 1 : 0));
	part.bits++;
}

/* Behind the eighth bit the part answers, until the fall behind the ninth. */
static void
clock_falls(void)
{
	must(chip.now - part.since >= HIGH_US, "a clock that is high too shortly");
	if (part.holds > 0)
		part.holds--;
	if (part.listens && part.bits == 8) {
		take_byte();
	} else if (part.bits == 9) {
		part.acknowledges = false;
		part.bits = 0;
	}
}

/* What the two pads do to the lines: an edge of the data under a high clock is a start or stop. */
static void
see_lines(void)
{
	const bool clock = chip.pads[BUS_CLOCK] != IS_LOW;

	if (clock != part.clock) {
		if (clock)
			clock_rises();
		else
			clock_falls();
		part.since = chip.now;
		part.clock = clock;
	} else if (clock && data_is_high() != part.data) {
		part.listens = part.data;
		part.bits = part.count = 0;
		part.acknowledges = false;
		memset(part.bytes, 0, sizeof(part.bytes));
	}
	part.data = data_is_high();
}

static void
put(uint32_t pad, pad_t as)
{
	must(pad < FAKE_PADS, "no such pad");
	must(pad == MASTER || pad == WORD || pad == CLOCK || pad == DATA || pad == BUS_DATA ||
	    pad == BUS_CLOCK, "a pad of another part");
	chip.pads[pad] = as;
	chip.signals[pad] = NO_SIGNAL;
	if (pad == BUS_DATA || pad == BUS_CLOCK) {
		part.is_the_bus = false;
		see_lines();
	}
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	must(!high, "a pad that is driven high toward the converter");
	put(pin, high ? IS_HIGH : IS_LOW);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	must(!up && !down, "a pull");
	put(pin, IS_INPUT);
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	must(pin == BUS_DATA && chip.pads[pin] == IS_INPUT, "a line read that is driven");
	return (data_is_high());
}

void
smlm_zephyr_i2c_claim(uint32_t bus, uint32_t data, uint32_t clock)
{
	must(bus == 0 && data == BUS_DATA && clock == BUS_CLOCK, "another bus");
	must(chip.pads[BUS_DATA] != IS_LOW && chip.pads[BUS_CLOCK] != IS_LOW,
	    "a line that is not let go");
	part.is_the_bus = true;
}

void	microphone_model_silence(bool is_silent)	{ part.is_silent = is_silent; }
uint8_t	microphone_model_register(uint8_t address)	{ return (part.registers[address]); }
uint32_t	microphone_model_writes(void)		{ return (part.writes); }

void
microphone_model_hold(uint32_t clocks)
{
	part.holds = clocks;
	part.data = data_is_high();
}

bool
microphone_model_lines_are_the_bus(void)
{
	return (part.is_the_bus && !part.acknowledges);
}

/* ---- the pads of the unit -------------------------------------------------- */

void
gpio_ll_set_output_enable_ctrl(gpio_dev_t *gpio, uint8_t pad, bool by_peripheral, bool inverted)
{
	must(gpio == &GPIO && !by_peripheral && !inverted && chip.pads[pad] == IS_LOW,
	    "an output of another kind");
}

void
gpio_ll_set_output_signal_matrix_source(gpio_dev_t *gpio, uint32_t pad, uint32_t signal,
    bool inverted)
{
	must(gpio == &GPIO && !inverted && (pad == MASTER || pad == WORD || pad == CLOCK),
	    "a signal at another pad");
	chip.signals[pad] = signal == SIG_GPIO_OUT_IDX ? NO_SIGNAL : (int)signal;
}

void
gpio_ll_set_input_signal_matrix_source(gpio_dev_t *gpio, uint32_t signal, uint32_t pad,
    bool inverted)
{
	must(gpio == &GPIO && !inverted && pad == DATA && signal == I2S1I_SD_IN_IDX &&
	    chip.pads[DATA] == IS_INPUT, "another input");
	chip.has_input = true;
}

bool
microphone_model_has_clocks(void)
{
	return (chip.pads[MASTER] == IS_LOW && chip.signals[MASTER] == I2S1_MCLK_OUT_IDX &&
	    chip.pads[WORD] == IS_LOW && chip.signals[WORD] == I2S1I_WS_OUT_IDX &&
	    chip.pads[CLOCK] == IS_LOW && chip.signals[CLOCK] == I2S1I_BCK_OUT_IDX &&
	    I2S1.started);
}

bool
microphone_model_is_still(void)
{
	return (chip.pads[MASTER] == IS_LOW && chip.signals[MASTER] == NO_SIGNAL &&
	    chip.pads[WORD] == IS_LOW && chip.signals[WORD] == NO_SIGNAL &&
	    chip.pads[CLOCK] == IS_LOW && chip.signals[CLOCK] == NO_SIGNAL && !I2S1.started);
}

/* ---- the unit -------------------------------------------------------------- */

static void
of(const i2s_dev_t *unit)
{
	must(unit == &I2S1 && I2S1.bus_clock && I2S1.core_clock, "a unit without its clock");
}

void
i2s_ll_enable_bus_clock(int id, bool enable)
{
	must(id == 1 && chip.locks > 0, "a register of every unit's without the lock");
	I2S1.bus_clock = enable;
}

void
i2s_ll_reset_register(int id)
{
	must(id == 1 && chip.locks > 0, "a register of every unit's without the lock");
}

void
i2s_ll_enable_core_clock(i2s_dev_t *unit, bool enable)
{
	must(unit == &I2S1 && chip.locks > 0, "a register of every unit's without the lock");
	unit->core_clock = enable;
}

void	i2s_ll_mclk_bind_to_rx_clk(i2s_dev_t *u)	{ of(u); u->gives_master = true; }
void	i2s_ll_rx_enable_clock(i2s_dev_t *u)		{ of(u); u->clock = true; }
void	i2s_ll_rx_clk_set_src(i2s_dev_t *u, int source)	{ of(u); u->source = source; }
void
i2s_ll_rx_set_mclk(i2s_dev_t *u, const hal_utils_clk_div_t *divisor)
{
	of(u);
	u->divisor = *divisor;
}
void	i2s_ll_rx_set_bck_div_num(i2s_dev_t *u, uint32_t n)	{ of(u); u->clocks_a_bit = n; }
void	i2s_ll_rx_set_slave_mod(i2s_dev_t *u, bool slave)	{ of(u); u->slave = slave; }
void	i2s_ll_rx_enable_tdm(i2s_dev_t *u)			{ of(u); u->in_turn = true; }
void
i2s_ll_rx_set_sample_bit(i2s_dev_t *u, uint8_t channel, int sample)
{
	of(u);
	u->channel_bits = channel;
	u->sample_bits = (uint32_t)sample;
}
void
i2s_ll_rx_set_half_sample_bit(i2s_dev_t *u, int bits)
{
	of(u);
	u->half_bits = (uint32_t)bits;
}
void	i2s_ll_rx_set_ws_width(i2s_dev_t *u, int bits)	{ of(u); u->word_bits = (uint32_t)bits; }
void	i2s_ll_rx_set_ws_idle_pol(i2s_dev_t *u, bool high)	{ of(u); u->word_rests_high = high; }
void	i2s_ll_rx_enable_msb_shift(i2s_dev_t *u, bool on)	{ of(u); u->shifted = on; }
void	i2s_ll_rx_enable_left_align(i2s_dev_t *u, bool on)	{ of(u); u->left = on; }
void	i2s_ll_rx_enable_big_endian(i2s_dev_t *u, bool on)	{ of(u); u->big_endian = on; }
void	i2s_ll_rx_set_bit_order(i2s_dev_t *u, bool first)	{ of(u); u->lsb_first = first; }
void	i2s_ll_rx_set_pcm_type(i2s_dev_t *u, int type)	{ of(u); u->packed = type != 0; }
void	i2s_ll_rx_enable_mono_mode(i2s_dev_t *u, bool on)	{ of(u); u->mono = on; }
void
i2s_ll_rx_set_chan_num(i2s_dev_t *u, int count)
{
	of(u);
	u->channels = (uint32_t)count;
}
void	i2s_ll_rx_set_active_chan_mask(i2s_dev_t *u, uint32_t mask)	{ of(u); u->mask = mask; }

void
i2s_ll_rx_set_eof_num(i2s_dev_t *u, int bytes)
{
	of(u);
	must(!u->started && bytes > 0 && bytes < 4096, "a count that the unit cannot take");
	u->eof_bytes = bytes;
}

void
i2s_ll_rx_reset(i2s_dev_t *u)
{
	of(u);
	must(!u->started, "a unit reset that runs");
	u->clean = true;
	chip.since_end = 0;
}

void
i2s_ll_rx_reset_fifo(i2s_dev_t *u)
{
	of(u);
	u->clean_queue = true;
}

void
i2s_ll_rx_start(i2s_dev_t *u)
{
	of(u);
	must(u->clean && u->clean_queue && chip.runs, "a start over what was there before");
	must(u->clock && u->gives_master && u->source == I2S_CLK_SRC_PLL_160M &&
	    160000000ll * 16 == 16000ll * 256 * (int64_t)(u->divisor.integer *
	    u->divisor.denominator + u->divisor.numerator) &&
	    u->clocks_a_bit * u->channels * u->channel_bits == 256, "another rate");
	must(!u->slave && u->in_turn && u->mono && !u->big_endian && u->left && u->shifted &&
	    !u->word_rests_high && !u->lsb_first && !u->packed && u->channels == PLACES &&
	    u->channel_bits == 16 && u->sample_bits == 16 && u->half_bits == 32 &&
	    u->word_bits == 32 && u->mask == 1u << SMLM_ZEPHYR_MICROPHONE_PLACE,
	    "another form than the converter's");
	u->started = true;
	u->clean = u->clean_queue = false;
}

void
i2s_ll_rx_stop(i2s_dev_t *u)
{
	of(u);
	u->started = false;
}

/* ---- the DMA --------------------------------------------------------------- */

static void
of_channel(const gdma_dev_t *gdma, uint32_t channel)
{
	must(gdma == &GDMA && channel == 1, "another channel");
}

void
gdma_ll_rx_reset_channel(gdma_dev_t *gdma, uint32_t channel)
{
	of_channel(gdma, channel);
	chip.runs = false;
	chip.halted = false;
	chip.piece = NULL;
}

void
gdma_ll_rx_connect_to_periph(gdma_dev_t *gdma, uint32_t channel, int peripheral)
{
	of_channel(gdma, channel);
	gdma->peripheral = peripheral;
}

void
gdma_ll_rx_enable_owner_check(gdma_dev_t *gdma, uint32_t channel, bool enable)
{
	of_channel(gdma, channel);
	gdma->checks_owner = enable;
}

void
gdma_ll_rx_enable_interrupt(gdma_dev_t *gdma, uint32_t channel, uint32_t mask, bool enable)
{
	of_channel(gdma, channel);
	gdma->enabled = enable ? gdma->enabled | mask : gdma->enabled & ~mask;
}

uint32_t
gdma_ll_rx_get_interrupt_status(gdma_dev_t *gdma, uint32_t channel, bool raw)
{
	of_channel(gdma, channel);
	return (raw ? gdma->told : gdma->told & gdma->enabled);
}

void
gdma_ll_rx_clear_interrupt_status(gdma_dev_t *gdma, uint32_t channel, uint32_t mask)
{
	of_channel(gdma, channel);
	gdma->told &= ~mask;
}

void
gdma_ll_rx_set_desc_addr(gdma_dev_t *gdma, uint32_t channel, uint32_t address)
{
	of_channel(gdma, channel);
	gdma->address = address;
}

/* Whether the DMA may write the piece: every one, where it was not told to look at marks. */
static bool
is_marked(const dma_descriptor_t *piece)
{
	return (!GDMA.checks_owner || piece->dw0.owner == DMA_DESCRIPTOR_BUFFER_OWNER_DMA);
}

/* The DMA comes to a piece, whose mark it looks at now or looked at before. */
static void
come_to(dma_descriptor_t *piece, bool may_write)
{
	if (!may_write) {
		chip.halted = true;
		GDMA.told |= GDMA_LL_EVENT_RX_DESC_ERROR;
		return;
	}
	must(piece->dw0.size % 4 == 0 && (uintptr_t)piece->buffer % 4 == 0,
	    "a piece that is not of words");
	chip.piece = piece;
	chip.written = 0;
	chip.next_is_marked = is_marked(piece->next);
}

/* An address has 32 bits there, and this host's may have more. */
void
gdma_ll_rx_start(gdma_dev_t *gdma, uint32_t channel)
{
	const uintptr_t above = (uintptr_t)gdma & ~(uintptr_t)UINT32_MAX;
	dma_descriptor_t *const first = (dma_descriptor_t *)(above | gdma->address);

	of_channel(gdma, channel);
	must(!chip.runs && gdma->peripheral == SOC_GDMA_TRIG_PERIPH_I2S1,
	    "a channel that is not ready");
	chip.runs = true;
	come_to(first, is_marked(first));
}

bool
microphone_model_has_halted(void)
{
	return (chip.halted);
}

static void
end_piece(void)
{
	dma_descriptor_t *const done = chip.piece;

	done->dw0.length = done->dw0.size;
	done->dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_CPU;
	come_to(done->next, chip.looks_ahead ? chip.next_is_marked : is_marked(done->next));
}

static void
write_level(int16_t level)
{
	if (!chip.runs || chip.halted)
		return;
	memcpy((uint8_t *)chip.piece->buffer + chip.written, &level, sizeof(level));
	chip.written += sizeof(level);
	chip.since_end += (int)sizeof(level);
	if (chip.written == chip.piece->dw0.size)
		end_piece();
	if (chip.since_end == I2S1.eof_bytes) {
		chip.since_end = 0;
		GDMA.told |= GDMA_LL_EVENT_RX_SUC_EOF;
		chip.ends++;
	}
}

/* The unit keeps the places of its mask, in their order. */
void
microphone_model_hear(int16_t level)
{
	if (!microphone_model_has_clocks())
		return;
	for (uint32_t place = 0; place < PLACES; place++)
		if ((I2S1.mask >> place & 1) != 0)
			write_level(!chip.has_input ? 0 :
			    place == SMLM_ZEPHYR_MICROPHONE_PLACE ? level : INT16_MIN);
}
