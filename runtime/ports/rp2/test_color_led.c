/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The signal of a strip of color LEDs, read back from its pad (port_test.h): the
 * board's own LED, a strip of one pixel, or on a board that has none a strip of two
 * on the contact GP15, with nothing wired there.  The strip, its generator and the
 * generator's interrupt are those of the board's table.
 *
 * A state machine of the second programmable I/O block samples the pad at each
 * cycle of the processor, through the input that the driver has on under a line that
 * it drives, and a DMA channel keeps the samples.
 * Every pulse is held to the LEDs' tolerance, the line's rest between two frames
 * to the latch time, and each frame to the color that was set: first with the
 * driver alone; then under a program that shows as fast as it can beside a
 * process that never waits, with the console at work; then with the engine given
 * up while a frame is out; then under a process that faults with a frame out and is
 * started again; and last a turn of the rainbow, each of its colors in its place.
 */

#include <string.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/regs/intctrl.h"
#include "hardware/resets.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/sync.h"

#include "board.h"
#include "chip_registers.h"
#include "core.h"
#include "cycle_count.h"
#include "dma_channels.h"
#include "generator.h"
#include "pin_level.h"
#include "port_test.h"
#include "rp2.h"
#include "start.h"

enum {
	CLOCK_MHZ = SYS_CLK_HZ / 1000000,
	WORDS = 600 * CLOCK_MHZ / 32,	/* 600 us, two frames of any here and a rest */
	FEW_WORDS = 70 * CLOCK_MHZ / 32, /* a frame alone, read well within a tick */
	SAMPLER = 0,		/* the state machine */
	CHANNEL = SMLM_RP2_CHANNELS,	/* past the drivers' */
	GAP = 5 * CLOCK_MHZ,	/* samples of a low time that is no bit's */
	FRAMES = 16,		/* more than a capture can have */
	EDGE_PAD = 15,		/* of the contact that the programs name */
	EDGE_PIXELS = 2,	/* of the programs' strip there */
	PIXELS = 3,		/* of the test's own strip */
	SUM = 85,		/* of the parts of each color of the program */
	CAPTURES = 200,
	RESETS = 50,
	LIVES = 4,		/* of a process with three restarts */
	CALLS = 100,
	TURN_US = 256 * 20000,	/* of the rainbow */
};
static_assert(EDGE_PIXELS <= PIXELS, "a place for either strip");

/*
 * What captures of frames of some pixels of some bits found, in nanoseconds: the
 * least and the most of each pulse, over all of them; and the pixels of every whole
 * frame of the last one.
 */
typedef enum { ZERO_HIGH, ZERO_LOW, ONE_HIGH, ONE_LOW, PULSES } pulse_t;
typedef struct {
	uint32_t	pixels;
	uint32_t	bits;
	uint32_t	least[PULSES];
	uint32_t	most[PULSES];
	uint32_t	rest;		/* the least between frames, or UINT32_MAX */
	uint32_t	frames;		/* the whole ones */
	uint32_t	broken;		/* of another count of bits */
	uint32_t	count;		/* the whole ones of the last capture */
	uint32_t	wire[FRAMES][PIXELS];
} seen_t;

static uint32_t samples[WORDS];

static const unsigned char racing[] = {
#embed "racing.img"
};
static const unsigned char rainbow[] = {
#embed "rainbow.img"
};
static const unsigned char restarting[] = {
#embed "restarting.img"
};

/* The state of the strip's entry in the board's table, and the strip's pixels. */
static void *strip;
static uint32_t length;

/* The places that an engine would reserve for the test's strips, one at a time. */
alignas(smlm_rp2_place_t) static unsigned char place[sizeof(smlm_rp2_place_t) +
    PIXELS * sizeof(uint32_t)];

/* The board's own LED, or the strip of the edge where the board has none. */
static bool
find_strip(void)
{
	for (uint32_t i = 0; i < smlm_board.device_count && length != 1; i++) {
		const smlm_device_t *const entry = &smlm_board.devices[i];
		bool own;

		if (entry->configure != smlm_color_led_configure)
			continue;
		own = entry->admits[
		    SMLM_KINDS_PARAMETER_ColorLed_strip_pixels].greatest == 1;
		if (!own &&
		    ((const smlm_color_led_strip_t *)entry->state)->pin != EDGE_PAD)
			continue;
		strip = entry->state;
		length = own ? 1 : EDGE_PIXELS;
	}
	return (strip != NULL);
}

static uint32_t
pad(void)
{
	return (((const smlm_color_led_strip_t *)strip)->pin);
}

/* The state machine of the strip's generator, whose number its DMA channel has. */
static uint32_t
machine(void)
{
	const smlm_rp2_generator_t *const port =
	    ((const smlm_color_led_strip_t *)strip)->generator->port;

	return (port->machine);
}

/*
 * Whether the pad follows its own pull down and then up, before anything drives it:
 * a part that a person has wired there and that holds a level is not driven against.
 * The pull down comes first, since a pad of the RP2350 that has been high is held up
 * by an input that is on.
 */
static bool
pad_is_free(void)
{
	io_rw_32 *const settings = &pads_bank0_hw->io[pad()];
	bool low, high;

	*settings = SMLM_CHIP_PAD_REST | PADS_BANK0_GPIO0_IE_BITS;
	low = (smlm_rp2_pin_levels() >> pad() & 1) == 0;
	*settings = (SMLM_CHIP_PAD_REST & ~PADS_BANK0_GPIO0_PDE_BITS) |
	    PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_IE_BITS;
	high = (smlm_rp2_pin_levels() >> pad() & 1) != 0;
	*settings = SMLM_CHIP_PAD_REST;
	return (low && high);
}

/* As the driver leaves the pad of a strip that has ended. */
static bool
pad_rests(void)
{
	return (!smlm_port_test_pin_driven(pad()) &&
	    pads_bank0_hw->io[pad()] == SMLM_CHIP_PAD_REST);
}

/* ---- the sampler ---- */

/* Words of samples, from the next time the line is high or from now. */
static void
sample(bool from_high, uint32_t words)
{
	enum { WAIT_HIGH = 0x20a0, IN_PIN = 0x4001, FIRST = 1 };
	pio_sm_hw_t *const sm = &pio1_hw->sm[SAMPLER];
	dma_channel_hw_t *const channel = &dma_hw->ch[CHANNEL];

	unreset_block_wait(RESETS_RESET_PIO1_BITS);
	hw_clear_bits(&pio1_hw->ctrl, 1u << SAMPLER);
	pio1_hw->instr_mem[0] = WAIT_HIGH;
	pio1_hw->instr_mem[FIRST] = IN_PIN;
	sm->clkdiv = 1u << PIO_SM0_CLKDIV_INT_LSB;
	sm->execctrl = FIRST << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    FIRST << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	/* Both joins off empty the queue; the first sample ends lowest. */
	sm->shiftctrl = 0;
	sm->shiftctrl = PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS |
	    PIO_SM0_SHIFTCTRL_IN_SHIFTDIR_BITS | PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS;
	sm->pinctrl = pad() << PIO_SM0_PINCTRL_IN_BASE_LSB;
	hw_set_bits(&pio1_hw->ctrl, 1u << (PIO_CTRL_SM_RESTART_LSB + SAMPLER));
	sm->instr = from_high ? 0 : FIRST;
	channel->read_addr = (uint32_t)(uintptr_t)&pio1_hw->rxf[SAMPLER];
	channel->write_addr = (uint32_t)(uintptr_t)samples;
	channel->transfer_count = words;
	channel->ctrl_trig = DREQ_PIO1_RX0 << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_EN_BITS;
	hw_set_bits(&pio1_hw->ctrl, 1u << SAMPLER);
}

static bool
sampled(void)
{
	return ((dma_hw->ch[CHANNEL].ctrl_trig &
	    DMA_CH0_CTRL_TRIG_BUSY_BITS) == 0);
}

/* Waits up to 10 ms for what done tells. */
static bool
within_10_ms(bool (*done)(void))
{
	const uint64_t until = smlm_rp2_now_us() + 10000;

	while (!done())
		if (smlm_rp2_now_us() > until)
			return (false);
	return (true);
}

/* ---- what the samples say ---- */

static void
begin(seen_t *seen, uint32_t pixels, uint32_t bits)
{
	*seen = (seen_t){ .pixels = pixels, .bits = bits, .rest = UINT32_MAX };
	for (uint32_t i = 0; i < PULSES; i++)
		seen->least[i] = UINT32_MAX;
}

static void
note(seen_t *seen, pulse_t pulse, uint32_t ns)
{
	if (ns < seen->least[pulse])
		seen->least[pulse] = ns;
	if (ns > seen->most[pulse])
		seen->most[pulse] = ns;
}

/* The time of so many samples, to the nanosecond below. */
static uint32_t
ns_of(uint32_t count)
{
	return (count * 1000 / CLOCK_MHZ);
}

/* Whether a pulse that is high for ns is a 1: longer than any 0 may be. */
static bool
one(uint32_t ns)
{
	return (ns > SMLM_COLOR_LED_ZERO_HIGH_NS + SMLM_COLOR_LED_TOLERANCE_NS);
}

/*
 * The frames of the samples, from the first pulse if they began with it, else from
 * the first rest.  The last low time has no end and tells nothing but that the
 * frame before it is whole.
 */
static void
look(seen_t *seen, bool from_start, uint32_t words)
{
	bool level = from_start, follows = from_start, whole = false;
	/* The sampler waited for a high level for one cycle before its first sample. */
	uint32_t run = from_start ? 1 : 0, high = 0, bits = 0;
	uint32_t value[PIXELS] = { 0 };

	seen->count = 0;
	for (uint32_t i = 0; i < words * 32; i++) {
		const bool now = (samples[i / 32] >> i % 32 & 1u) != 0;

		run++;
		/* The rest after a frame, whose last bit has only a high time. */
		if (!level && !now && run == GAP) {
			whole = follows && bits == seen->pixels * seen->bits &&
			    seen->count < FRAMES;
			if (whole) {
				memcpy(seen->wire[seen->count++], value,
				    sizeof(value));
				seen->frames++;
			} else if (follows)
				seen->broken++;
			follows = true;
			bits = 0;
			memset(value, 0, sizeof(value));
		}
		if (level == now)
			continue;
		if (level) {
			high = ns_of(run - 1);
			if (follows && bits < seen->pixels * seen->bits) {
				note(seen, one(high) ? ONE_HIGH : ZERO_HIGH, high);
				value[bits / seen->bits] =
				    value[bits / seen->bits] << 1 | one(high);
			}
			bits++;
		} else if (run > GAP) {
			/* The samples have the whole rest after a whole frame. */
			if (whole && ns_of(run - 1) < seen->rest)
				seen->rest = ns_of(run - 1);
		} else if (follows)
			note(seen, one(high) ? ONE_LOW : ZERO_LOW,
			    ns_of(run - 1));
		level = now;
		run = 1;
	}
}

/* Whether a frame of the last capture is there and had these words on the wire. */
static bool
was_sent(const seen_t *seen, uint32_t frame, const uint32_t wire[])
{
	return (frame < seen->count &&
	    memcmp(seen->wire[frame], wire, seen->pixels * sizeof(wire[0])) == 0);
}

/* The whole frames of every capture and their pulses. */
static bool
judge_pulses(const char *name, const seen_t *seen)
{
	static const struct {
		const char	*least;
		const char	*most;
		uint32_t	 wanted;
	} pulses[PULSES] = {
		[ZERO_HIGH] = { "0 high, least ns", "0 high, most ns",
		    SMLM_COLOR_LED_ZERO_HIGH_NS },
		[ZERO_LOW] = { "0 low, least ns", "0 low, most ns",
		    SMLM_COLOR_LED_ZERO_LOW_NS },
		[ONE_HIGH] = { "1 high, least ns", "1 high, most ns",
		    SMLM_COLOR_LED_ONE_HIGH_NS },
		[ONE_LOW] = { "1 low, least ns", "1 low, most ns",
		    SMLM_COLOR_LED_ONE_LOW_NS },
	};
	bool ok = true;

	smlm_port_test_value(name, "frames", seen->frames);
	for (uint32_t i = 0; i < PULSES; i++) {
		smlm_port_test_value(name, pulses[i].least, seen->least[i]);
		smlm_port_test_value(name, pulses[i].most, seen->most[i]);
		ok &= SMLM_COLOR_LED_WITHIN(seen->least[i], pulses[i].wanted) &&
		    SMLM_COLOR_LED_WITHIN(seen->most[i], pulses[i].wanted);
	}
	if (!ok)
		return (smlm_port_test_fail(name, "a pulse out of tolerance", 0));
	if (seen->broken != 0 || seen->frames == 0)
		return (smlm_port_test_fail(name, "broken frames",
		    seen->broken));
	return (true);
}

/* Those, and the rest between two of them. */
static bool
judge(const char *name, const seen_t *seen)
{
	if (!judge_pulses(name, seen))
		return (false);
	if (seen->rest == UINT32_MAX)
		return (smlm_port_test_fail(name, "no rest between frames", 0));
	smlm_port_test_value(name, "rest, least ns", seen->rest);
	return (seen->rest >= SMLM_COLOR_LED_LATCH_NS ||
	    smlm_port_test_fail(name, "the latch cut short", seen->rest));
}

/* ---- the driver alone ---- */

/* Out of line, so that one function calls through the driver's table. */
[[gnu::noinline]] static uint32_t
call_strip(void *state, uint32_t operation, uint32_t first, uint32_t second)
{
	return ((uint32_t)smlm_color_led_calls[operation](state, first, second,
	    0));
}

/* The strip's last pixel. */
static uint32_t
set(uint32_t color)
{
	return (call_strip(place,
	    SMLM_KINDS_OPERATION_ColorLed_strip_set, length - 1, color));
}

static uint32_t
show(void)
{
	return (call_strip(place,
	    SMLM_KINDS_OPERATION_ColorLed_strip_show, 0, 0));
}

static bool
configured(uint32_t end)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_default,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = length,
	};

	smlm_color_led_configure(strip, NULL, place, parameters, NULL, end);
	return (set(0) == SMLM_KINDS_ERROR_ColorLed_strip_set_Busy &&
	    within_10_ms(smlm_rp2_quiet));
}

/*
 * Two frames of each color, the second started as soon as the first has ended: a
 * 0 and a 1 in every place, and three parts that differ.
 */
static bool
alone(void)
{
	static const uint32_t colors[] = { 0xaaaaaa, 0x555555, 0x000000,
	    0xffffff, 0x112233 };
	static const uint32_t sent[] = { 0xaaaaaa, 0x555555, 0x000000,
	    0xffffff, 0x221133 };
	uint32_t wire[PIXELS] = { 0 };
	seen_t seen;

	begin(&seen, length, 24);
	if (!configured(SMLM_KINDS_END_ColorLed_strip_hold))
		return (smlm_port_test_fail("alone", "not configured", 0));
	for (uint32_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
		sample(true, WORDS);
		if (set(colors[i]) != 0 || show() != 0 ||
		    set(0) != SMLM_KINDS_ERROR_ColorLed_strip_set_Busy ||
		    show() != SMLM_KINDS_ERROR_ColorLed_strip_show_Busy)
			return (smlm_port_test_fail("alone", "answers", i));
		if (!within_10_ms(smlm_rp2_quiet) || show() != 0 ||
		    !within_10_ms(sampled) || !within_10_ms(smlm_rp2_quiet))
			return (smlm_port_test_fail("alone", "no end", i));
		look(&seen, true, WORDS);
		wire[length - 1] = sent[i];
		if (seen.count != 2 || !was_sent(&seen, 0, wire) ||
		    !was_sent(&seen, 1, wire))
			return (smlm_port_test_fail("alone", "sent",
			    seen.wire[0][length - 1]));
		smlm_port_test_pass();
	}
	smlm_port_test_value("alone", "sent", seen.wire[1][length - 1]);
	return (judge("alone", &seen));
}

/*
 * A strip of three pixels, of three bytes and of four, on the same pad, from the
 * state machine of the board's strips: a pixel ends where the next begins, and each
 * order's bytes come as they should.
 */
SMLM_RP2_GENERATOR(longer, SMLM_RP2_STRIP_MACHINE, PIXELS);

static bool
longer_strip(void)
{
	static const uint32_t colors[PIXELS] = { 0xff112233, 0x00ffffff,
	    0xaa5500ff };
	static const struct {
		uint32_t	order;
		uint32_t	bits;
		uint32_t	wire[PIXELS];
	} orders[] = {
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rgb, 24,
		    { 0x112233, 0xffffff, 0x5500ff } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_grbw, 32,
		    { 0x221133ff, 0xffffff00, 0x0055ffaa } },
	};
	smlm_color_led_strip_t three = { .generator = &longer, .pin = pad() };
	int64_t parameters[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = PIXELS };
	seen_t seen;

	for (uint32_t i = 0; i < sizeof(orders) / sizeof(orders[0]); i++) {
		begin(&seen, PIXELS, orders[i].bits);
		parameters[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    orders[i].order;
		smlm_color_led_configure(&three, NULL, place, parameters, NULL,
		    SMLM_KINDS_END_ColorLed_strip_hold);
		if (!within_10_ms(smlm_rp2_quiet))
			return (smlm_port_test_fail("longer", "no end", i));
		for (uint32_t p = 0; p < PIXELS; p++)
			if (call_strip(place,
			    SMLM_KINDS_OPERATION_ColorLed_strip_set, p,
			    colors[p]) != 0)
				return (smlm_port_test_fail("longer", "set", p));
		sample(true, WORDS);
		if (call_strip(place, SMLM_KINDS_OPERATION_ColorLed_strip_show,
		    0, 0) != 0 || !within_10_ms(smlm_rp2_quiet) ||
		    call_strip(place, SMLM_KINDS_OPERATION_ColorLed_strip_show,
		    0, 0) != 0 || !within_10_ms(sampled) ||
		    !within_10_ms(smlm_rp2_quiet))
			return (smlm_port_test_fail("longer", "show", i));
		look(&seen, true, WORDS);
		if (seen.count != 2 || !was_sent(&seen, 0, orders[i].wire) ||
		    !was_sent(&seen, 1, orders[i].wire))
			return (smlm_port_test_fail("longer", "sent", seen.count));
		if (!judge("longer", &seen))
			return (false);
	}
	return (true);
}

/* What each function takes, in cycles, with no handler between. */
static bool
costs(void)
{
	enum { SET, SHOW, RESET, NOTHING, PARTS };
	static const char *const names[PARTS] = { "set, cycles",
	    "show, cycles", "reset under off, cycles", "reading, cycles" };
	uint32_t most[PARTS] = { 0 };

	if (!configured(SMLM_KINDS_END_ColorLed_strip_off))
		return (smlm_port_test_fail("costs", "not configured", 0));
	smlm_rp2_cycles_begin();
	for (uint32_t i = 0; i < CALLS; i++)
		for (uint32_t part = 0; part < PARTS; part++) {
			const uint32_t mask = save_and_disable_interrupts();
			const uint32_t from = smlm_rp2_cycles();
			uint32_t taken;

			if (part == SET)
				(void)set(i);
			else if (part == SHOW)
				(void)show();
			else if (part == RESET)
				smlm_color_led_reset(place,
				    SMLM_KINDS_END_ColorLed_strip_off);
			taken = smlm_rp2_cycles_between(from,
			    smlm_rp2_cycles());
			restore_interrupts(mask);
			if (taken > most[part])
				most[part] = taken;
			if (!within_10_ms(smlm_rp2_quiet))
				return (smlm_port_test_fail("costs", "no end",
				    part));
			smlm_port_test_pass();
		}
	for (uint32_t part = 0; part < PARTS; part++)
		smlm_port_test_value("costs", names[part], most[part]);
	return (pad_rests() ||
	    smlm_port_test_fail("costs", "not at rest after off", pad()));
}

/* ---- under an engine ---- */

static smlm_engine_t *
loaded(const unsigned char *program, size_t bytes)
{
	const smlm_image_t image = { .bytes = program, .size = bytes };
	smlm_engine_t *engine;
	smlm_config_t config;

	if (!smlm_ready_config(smlm_rp2_arena().bytes, smlm_kinds_table,
	    SMLM_KINDS_COUNT, &smlm_board, &config))
		return (NULL);
	engine = smlm_port_test_engine(&config);
	if (engine == NULL || smlm_ready_load(engine, &image) != SMLM_OK)
		return (NULL);
	return (engine);
}

static void
turn(smlm_engine_t *engine, uint32_t fuel)
{
	smlm_port_test_pass();
	smlm_rp2_doorbell_clear();
	(void)smlm_run(engine, fuel, SMLM_NEVER);
}

static bool
frame_out(void)
{
	return (smlm_core_line_is_on(PIO0_IRQ_0 + machine()));
}

static bool
no_frame_out(void)
{
	return (!frame_out());
}

/* Past the configuration's frame, which has no color. */
static bool
begun(smlm_engine_t *engine)
{
	turn(engine, 1);
	return (within_10_ms(no_frame_out));
}

/* Ends the engine and waits until the strip is dark. */
static bool
ended(smlm_engine_t *engine)
{
	smlm_reset_devices(engine);
	smlm_port_test_quiesce();
	return (within_10_ms(smlm_rp2_quiet));
}

/* The bytes on the wire of the color at the place hue of the rainbow. */
static uint32_t
rainbow_at(uint32_t hue)
{
	if (hue < 85)
		return (hue << 16 | (85 - hue) << 8);
	if (hue < 170)
		return ((170 - hue) << 16 | (hue - 85));
	return ((hue - 170) << 8 | (255 - hue));
}

/* A whole turn of the rainbow, every frame of it, from the first of the program. */
static bool
turns_the_rainbow(void)
{
	smlm_engine_t *const engine = loaded(rainbow, sizeof(rainbow));
	const uint64_t from = smlm_rp2_now_us();
	uint32_t wire[PIXELS] = { 0 };
	seen_t seen;

	begin(&seen, length, 24);
	if (engine == NULL)
		return (smlm_port_test_fail("rainbow", "no engine", 0));
	if (!begun(engine))
		return (smlm_port_test_fail("rainbow", "no end", 0));
	for (uint32_t hue = 0; hue < 256; hue++) {
		sample(true, FEW_WORDS);
		while (!sampled()) {
			turn(engine, 1000);
			if (smlm_rp2_now_us() - from > 8 * TURN_US)
				return (smlm_port_test_fail("rainbow",
				    "no frame", hue));
		}
		look(&seen, true, FEW_WORDS);
		wire[0] = rainbow_at(hue);
		if (seen.count != 1 || !was_sent(&seen, 0, wire))
			return (smlm_port_test_fail("rainbow", "another color",
			    seen.wire[0][0]));
	}
	smlm_port_test_value("rainbow", "a turn, us",
	    (uint32_t)(smlm_rp2_now_us() - from));
	return (ended(engine) ? judge_pulses("rainbow", &seen) :
	    smlm_port_test_fail("rainbow", "not ended", 0));
}

/*
 * A process that lights the strip's last pixel, and then the first too and faults with
 * that frame out; each life as the one before, by what the program knows.  So the
 * faulting life's frame is whole and a dark one follows it, and the first frame of the
 * next life has the last pixel alone.
 */
static bool
starts_again(void)
{
	enum { RED_WIRE = 0x005500, BLUE_WIRE = 0x000055 };
	static const uint32_t dark[PIXELS];
	smlm_engine_t *const engine = loaded(restarting, sizeof(restarting));
	const uint64_t from = smlm_rp2_now_us();
	uint32_t first[PIXELS] = { 0 }, second[PIXELS];
	seen_t seen;

	first[length - 1] = RED_WIRE;
	memcpy(second, first, sizeof(second));
	second[0] = BLUE_WIRE;
	begin(&seen, length, 24);
	if (engine == NULL)
		return (smlm_port_test_fail("restarted", "no engine", 0));
	if (!begun(engine))
		return (smlm_port_test_fail("restarted", "no end", 0));
	for (uint32_t i = 0; i < 2 * LIVES - 1; i++) {
		const bool begins = i % 2 == 0;

		sample(true, WORDS);
		while (!sampled()) {
			turn(engine, 100);
			if (smlm_rp2_now_us() - from > 1000000)
				return (smlm_port_test_fail("restarted",
				    "no frame", i));
		}
		look(&seen, true, WORDS);
		if (begins && (seen.count != 1 || !was_sent(&seen, 0, first)))
			return (smlm_port_test_fail("restarted",
			    "another first frame", seen.wire[0][0]));
		if (!begins && (seen.count != 2 || !was_sent(&seen, 0, second) ||
		    !was_sent(&seen, 1, dark)))
			return (smlm_port_test_fail("restarted", "not dark",
			    seen.wire[1][0]));
	}
	return (ended(engine) ? judge("restarted", &seen) :
	    smlm_port_test_fail("restarted", "not ended", 0));
}

/* Whether a frame is one of the racing program's: a color of its in the last pixel. */
static bool
of_the_race(const uint32_t wire[])
{
	const uint32_t last = wire[length - 1];

	return ((last >> 16) + (last >> 8 & 0xff) + (last & 0xff) == SUM &&
	    (length == 1 || wire[0] == 0));
}

static bool
beside_a_busy_process(void)
{
	smlm_engine_t *const engine = loaded(racing, sizeof(racing));
	uint32_t unlike = 0;
	seen_t seen;

	begin(&seen, length, 24);
	if (engine == NULL)
		return (smlm_port_test_fail("beside", "no engine", 0));
	/* Past the configuration's frame, which has no color. */
	for (uint32_t i = 0; i < 20; i++)
		turn(engine, 1000);
	for (uint32_t i = 0; i < CAPTURES; i++) {
		sample(false, WORDS);
		while (!sampled())
			turn(engine, 100 + i % 50);
		if (i % 10 == 0)
			smlm_port_test_say("beside: the console at work");
		look(&seen, false, WORDS);
		for (uint32_t f = 0; f < seen.count; f++)
			unlike += !of_the_race(seen.wire[f]);
	}
	if (!ended(engine))
		return (smlm_port_test_fail("beside", "no end", 0));
	return ((unlike == 0 || smlm_port_test_fail("beside",
	    "frames of two colors", unlike)) && judge("beside", &seen));
}

/*
 * An engine given up while a frame is out: the machine takes no other until that
 * frame, whole, and the dark one after it have ended, and then nothing runs.
 */
static bool
given_up(void)
{
	smlm_config_t config = { .normal_bytes = 4096 };
	static const uint32_t dark[PIXELS];
	smlm_engine_t *engine, *refused;
	seen_t seen;

	begin(&seen, length, 24);
	for (uint32_t i = 0; i < RESETS; i++) {
		engine = loaded(racing, sizeof(racing));
		if (engine == NULL)
			return (smlm_port_test_fail("given up", "no engine", i));
		for (uint32_t turns = 0; turns < 20; turns++)
			turn(engine, 1000);
		if (!within_10_ms(no_frame_out))
			return (smlm_port_test_fail("given up", "no end", i));
		/* In turns far shorter than a frame, which is so whole. */
		sample(true, WORDS);
		while (!frame_out())
			turn(engine, 20 + i);
		smlm_reset_devices(engine);
		smlm_port_test_quiesce();
		if (smlm_rp2_quiet() ||
		    smlm_port_test_init(&refused, &config) != SMLM_ERR_PORT)
			return (smlm_port_test_fail("given up", "quiet", i));
		if (!within_10_ms(smlm_rp2_quiet) || !within_10_ms(sampled))
			return (smlm_port_test_fail("given up", "no end", i));
		look(&seen, true, WORDS);
		if (seen.count != 2 || !of_the_race(seen.wire[0]) ||
		    !was_sent(&seen, 1, dark))
			return (smlm_port_test_fail("given up", "not dark",
			    seen.wire[1][length - 1]));
		if (!pad_rests() || frame_out() || (dma_hw->ch[machine()].ctrl_trig &
		    DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0)
			return (smlm_port_test_fail("given up", "at work", i));
	}
	smlm_port_test_value("given up", "engines", RESETS);
	return (judge("given up", &seen));
}

bool
smlm_port_test_run(void)
{
	bool ok;

	if (!find_strip())
		return (smlm_port_test_fail("strip", "none on the board", 0));
	if (!pad_is_free())
		return (smlm_port_test_fail("strip", "a part holds the pad", pad()));
	smlm_port_test_value("strip", "pad", pad());
	ok = smlm_port_test_report("alone", alone());
	ok &= smlm_port_test_report("longer", longer_strip());
	ok &= smlm_port_test_report("costs", costs());
	ok &= smlm_port_test_report("beside", beside_a_busy_process());
	ok &= smlm_port_test_report("given up", given_up());
	ok &= smlm_port_test_report("restarted", starts_again());
	ok &= smlm_port_test_report("rainbow", turns_the_rainbow());
	return (ok);
}

void
smlm_port_test_device_irq(void)
{
	smlm_port_test_device_off();
}
