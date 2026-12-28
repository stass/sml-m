/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses on the board, with nothing wired to it (port_test.h).
 * The first programmable I/O block, which the recorder leaves alone, has the other
 * side: one state machine samples the recorder's two pads into memory, so that every
 * time and every pulse is held to what was on the wire; and another plays a wire on
 * the pad that is listened to, from the moment at which the trigger rises.  On a line
 * that answers its own pulse the processor plays the part, by the pad's overrides.
 *
 * The cases run with the recorder alone, with its handler delayed, and beside a strip's
 * frames, a console that writes and a DMA channel that never pauses.  While the
 * processor plays a part itself, it writes nothing and begins no further frame.
 */

#include <stdint.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/resets.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/systick.h"

#include "board.h"
#include "generator.h"
#include "port_test.h"
#include "recorder.h"
#include "recorder_block.h"
#include "rp2.h"
#include "state_machine.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* The pads: the line and the trigger next to it, which one instruction samples. */
enum { LINE = 4, TRIGGER = 5, STRIP_PAD = 6 };

/*
 * The machines and channels past the color LEDs' and the recorder's, and the programs'
 * places at the end of the block's memory, past the color LEDs'.
 */
enum { SAMPLER = 2, PLAYER = 3 };
enum { STEADY_CHANNEL = 9, PLAYER_CHANNEL = 10, SAMPLER_CHANNEL = 11 };
enum { PLAYER_WAITS = 27, PLAYER_LEVEL = 28, PLAYER_HOLDS = 30, SAMPLE = 31 };

enum {
	ROOM = 84,
	GUARD = 0xa5a5,
	CYCLE_NS = 1000 / (SYS_CLK_HZ / 1000000),
	SAMPLES_IN_WORD = 16,
	WORDS = 8192,
	SAMPLES = WORDS * SAMPLES_IN_WORD,
	SLACK_NS = 4000,		/* what the recorder owes */
	END_US = 200,			/* the most from a turn's time to its report */
	END_CYCLES = 125 * 100,		/* the most of the handler */
	SETTLES_US = 30,
	STRIP_PIXELS = 60
};

static const smlm_rp2_line_t answers_itself = { .heard = LINE, .played = LINE };
static const smlm_rp2_line_t has_trigger = { .heard = LINE, .played = TRIGGER };

static uint32_t samples[WORDS];
static uint32_t cycles_of_sample;

/* The wire that the player plays, a word for each level: the level, then its cycles. */
static uint32_t wire[2 * ROOM];
static uint32_t wire_count;

/* What the turn's handler found. */
static struct {
	volatile uint32_t	ends;
	smlm_rp2_reply_t	reply;
	uint64_t		at;
	uint32_t		cycles;
} seen;

static uint16_t room[1 + ROOM + 1];

/* The worst of all turns so far. */
static struct {
	uint32_t	time_ns;	/* a time from what was on the wire */
	uint32_t	pulse_least_ns;	/* a pulse longer than was asked for */
	uint32_t	pulse_most_ns;
	uint32_t	report_us;	/* a turn's length at the report */
	uint32_t	cycles;		/* the handler's */
	uint32_t	turns;
} worst = { .pulse_least_ns = UINT32_MAX };

/* What works beside the recorder, and what it has done. */
static struct {
	bool		on;
	uint32_t	frames;
	uint32_t	lines;
} load;

/* The sampler waited for its channel, so that samples are missing. */
static bool sampler_waited;

void
smlm_rp2_recorder_irq(void)
{
	const uint32_t before = systick_hw->cvr;

	if (!smlm_rp2_recorder_end(&seen.reply))
		return;
	seen.cycles = (before - systick_hw->cvr) & M0PLUS_SYST_CVR_BITS;
	seen.at = smlm_rp2_now_us();
	seen.ends++;
}

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail("board_recorder", what, value));
}

/* ------------------------------------------------- the first block's two machines */

static bool
runs(uint32_t channel)
{
	return ((dma_hw->ch[channel].ctrl_trig &
	    DMA_CH0_CTRL_TRIG_BUSY_BITS) != 0);
}

static void
channel_stop(uint32_t channel)
{
	hw_clear_bits(&dma_hw->ch[channel].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
	dma_hw->abort = 1u << channel;
	while (runs(channel))
		continue;
}

/* The machine as new, with an instruction executed; the color LEDs' go on. */
static void
machine_begin(uint32_t machine, uint32_t instruction)
{
	hw_set_bits(&pio0_hw->ctrl, 1u << (PIO_CTRL_SM_RESTART_LSB + machine) |
	    1u << (PIO_CTRL_CLKDIV_RESTART_LSB + machine));
	pio0_hw->sm[machine].instr = instruction;
}

static void
machine_stop(uint32_t machine, uint32_t channel)
{
	hw_clear_bits(&pio0_hw->ctrl, 1u << machine);
	channel_stop(channel);
	/* A change of the join empties both queues. */
	hw_xor_bits(&pio0_hw->sm[machine].shiftctrl, PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS);
	hw_xor_bits(&pio0_hw->sm[machine].shiftctrl, PIO_SM0_SHIFTCTRL_FJOIN_RX_BITS);
}

static bool
sampler_runs(void)
{
	const bool waited = (pio0_hw->fdebug &
	    1u << (PIO_FDEBUG_RXSTALL_LSB + SAMPLER)) != 0;

	/* Once the memory is full, the sampler waits for ever. */
	if (!runs(SAMPLER_CHANNEL))
		return (false);
	sampler_waited |= waited;
	return (true);
}

/* Both pads from now on, until the memory is full: at least so many microseconds. */
static void
sampler_start(uint32_t us)
{
	pio_sm_hw_t *const machine = &pio0_hw->sm[SAMPLER];
	dma_channel_hw_t *const channel = &dma_hw->ch[SAMPLER_CHANNEL];

	machine_stop(SAMPLER, SAMPLER_CHANNEL);
	cycles_of_sample = us * (SYS_CLK_HZ / 1000000) / SAMPLES + 1;
	pio0_hw->instr_mem[SAMPLE] = IN(PINS, 2);
	machine->clkdiv = cycles_of_sample << PIO_SM0_CLKDIV_INT_LSB;
	machine->execctrl = SAMPLE << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    SAMPLE << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	machine->shiftctrl = PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS |
	    PIO_SM0_SHIFTCTRL_IN_SHIFTDIR_BITS;
	machine->pinctrl = LINE << PIO_SM0_PINCTRL_IN_BASE_LSB;
	machine_begin(SAMPLER, JUMP(SAMPLE));
	channel->read_addr = (uint32_t)(uintptr_t)&pio0_hw->rxf[SAMPLER];
	channel->write_addr = (uint32_t)(uintptr_t)samples;
	channel->transfer_count = WORDS;
	channel->ctrl_trig = (DREQ_PIO0_RX0 + SAMPLER) <<
	    DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    SAMPLER_CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_HIGH_PRIORITY_BITS | DMA_CH0_CTRL_TRIG_EN_BITS;
	pio0_hw->fdebug = 1u << (PIO_FDEBUG_RXSTALL_LSB + SAMPLER);
	sampler_waited = false;
	hw_set_bits(&pio0_hw->ctrl, 1u << SAMPLER);
}

/* One more level of the wire, which keeps the last for good. */
static void
then(bool high, uint32_t ns)
{
	/* The level's own cycle, the count's and the last pass are three of them. */
	if (wire_count < COUNT(wire))
		wire[wire_count++] = (ns / CYCLE_NS - 3) << 1 | (high ? 1 : 0);
}

/*
 * The wire on the line's pad, its first level from now and the time of it from the
 * trigger's rise.
 */
static void
player_start(void)
{
	pio_sm_hw_t *const machine = &pio0_hw->sm[PLAYER];
	dma_channel_hw_t *const channel = &dma_hw->ch[PLAYER_CHANNEL];

	machine_stop(PLAYER, PLAYER_CHANNEL);
	/* The one wait of these programs for a pad by its number. */
	pio0_hw->instr_mem[PLAYER_WAITS] = 1u << 13 | 1u << 7 | TRIGGER;
	pio0_hw->instr_mem[PLAYER_LEVEL] = OUT(PINS, 1);
	pio0_hw->instr_mem[PLAYER_LEVEL + 1] = OUT(X, 31);
	pio0_hw->instr_mem[PLAYER_HOLDS] = JUMP_X_DOWN(PLAYER_HOLDS);
	machine->clkdiv = 1u << PIO_SM0_CLKDIV_INT_LSB;
	machine->execctrl = PLAYER_HOLDS << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    PLAYER_LEVEL << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	machine->shiftctrl = PIO_SM0_SHIFTCTRL_AUTOPULL_BITS |
	    PIO_SM0_SHIFTCTRL_OUT_SHIFTDIR_BITS;
	machine->pinctrl = 1u << PIO_SM0_PINCTRL_SET_COUNT_LSB |
	    1u << PIO_SM0_PINCTRL_OUT_COUNT_LSB |
	    LINE << PIO_SM0_PINCTRL_SET_BASE_LSB |
	    LINE << PIO_SM0_PINCTRL_OUT_BASE_LSB;
	machine_begin(PLAYER, SET(PINS, wire[0] & 1));
	machine->instr = SET(DIRECTIONS, 1);
	machine->instr = JUMP(PLAYER_WAITS);
	io_bank0_hw->io[LINE].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_PIO0_0 <<
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_LSB;
	channel->read_addr = (uint32_t)(uintptr_t)wire;
	channel->write_addr = (uint32_t)(uintptr_t)&pio0_hw->txf[PLAYER];
	channel->transfer_count = wire_count;
	channel->ctrl_trig = (DREQ_PIO0_TX0 + PLAYER) <<
	    DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    PLAYER_CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_INCR_READ_BITS |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB |
	    DMA_CH0_CTRL_TRIG_HIGH_PRIORITY_BITS | DMA_CH0_CTRL_TRIG_EN_BITS;
	hw_set_bits(&pio0_hw->ctrl, 1u << PLAYER);
}

/* ------------------------------------------------------------- what works beside it */

SMLM_RP2_GENERATOR(beside, SMLM_RP2_STRIP_MACHINE, STRIP_PIXELS);
static smlm_color_led_strip_t strip = { .generator = &beside, .pin = STRIP_PAD };

/* Out of line, so that one function calls through the driver's table. */
[[gnu::noinline]] static uint32_t
call_strip(uint32_t operation)
{
	return ((uint32_t)smlm_color_led_calls[operation](&strip, 0, 0, 0));
}

/* The strip's program goes to its block before any other machine of it runs. */
static void
load_begin(void)
{
	static const int64_t parameters[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_default,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = STRIP_PIXELS };
	static uint32_t from, to;
	dma_channel_hw_t *const channel = &dma_hw->ch[STEADY_CHANNEL];

	machine_stop(SAMPLER, SAMPLER_CHANNEL);
	machine_stop(PLAYER, PLAYER_CHANNEL);
	smlm_color_led_configure(&strip, NULL, NULL, parameters, NULL,
	    SMLM_KINDS_END_ColorLed_strip_hold);
	channel->read_addr = (uint32_t)(uintptr_t)&from;
	channel->write_addr = (uint32_t)(uintptr_t)&to;
	channel->transfer_count = UINT32_MAX;
	channel->ctrl_trig = DREQ_FORCE << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    STEADY_CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB | DMA_CH0_CTRL_TRIG_EN_BITS;
	load.on = true;
}

static void
load_end(void)
{
	const uint64_t until = smlm_rp2_now_us() + 10000;

	load.on = false;
	channel_stop(STEADY_CHANNEL);
	while (smlm_rp2_now_us() < until)
		smlm_port_test_pass();
}

/* While a turn is under way: the next frame at once, and a line at first and then. */
static void
work(uint32_t pass)
{
	smlm_port_test_pass();
	if (!load.on)
		return;
	load.frames += call_strip(SMLM_KINDS_OPERATION_ColorLed_strip_show) == 0;
	if (pass % 20000 == 1) {
		smlm_port_test_say("board_recorder: the console is at work");
		load.lines++;
	}
}

/* ------------------------------------------------- the part that the processor plays */

/* The part of a line that answers itself pulls its pad low, or lets it go. */
static void
part(bool pulls, uint32_t us)
{
	const uint64_t until = smlm_rp2_now_us() + us;
	const uint32_t whose = io_bank0_hw->io[LINE].ctrl &
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS;

	io_bank0_hw->io[LINE].ctrl = whose | (pulls ?
	    IO_BANK0_GPIO0_CTRL_OUTOVER_VALUE_LOW <<
	    IO_BANK0_GPIO0_CTRL_OUTOVER_LSB |
	    IO_BANK0_GPIO0_CTRL_OEOVER_VALUE_ENABLE <<
	    IO_BANK0_GPIO0_CTRL_OEOVER_LSB : 0);
	while (smlm_rp2_now_us() < until)
		continue;
}

/* A sensor's 40 bits, behind the end of the pulse, with the low behind the last. */
static void
sensor(void)
{
	const uint32_t bits[2] = { 0x8c02fd01, 0x8a000000 };

	while ((sio_hw->gpio_in >> LINE & 1u) != 0)
		continue;
	while ((sio_hw->gpio_in >> LINE & 1u) == 0)
		continue;
	part(false, 30);
	part(true, 80);
	part(false, 80);
	for (uint32_t i = 0; i < 40; i++) {
		part(true, 50);
		part(false, bits[i / 32] << i % 32 >> 31 != 0 ? 70 : 27);
	}
	part(true, 50);
	part(false, 0);
}

/* ------------------------------------------------------------------- one turn */

/* What a turn is played with. */
typedef struct play {
	smlm_rp2_line_t	line;
	uint32_t	pulse_us;
	uint32_t	count;
	uint32_t	masked_us;	/* the time from the start with no handler */
	uint32_t	ends_us;	/* what the turn lasts, or 0 for its whole time */
	bool		plays_part;	/* the processor answers as a sensor */
	bool		blurred;	/* the wire changes faster than any look */
} play_t;

/* The level of a pad in a sample, both of which lie in one word. */
static bool
sample(uint32_t at, uint32_t pad)
{
	return ((samples[at / SAMPLES_IN_WORD] >>
	    (at % SAMPLES_IN_WORD * 2 + pad - LINE) & 1u) != 0);
}

/* The first sample from at on in which the pad has the level. */
static uint32_t
next(uint32_t at, uint32_t pad, bool high)
{
	while (at < SAMPLES && sample(at, pad) != high)
		at++;
	return (at);
}

static uint32_t
ns_of(uint32_t count)
{
	return (count * cycles_of_sample * CYCLE_NS);
}

static void
most(uint32_t *kept, uint32_t value)
{
	if (value > *kept)
		*kept = value;
}

/* The pulse on its pad: never shorter than asked for, and at most the slack longer. */
static bool
judge_pulse(const play_t *play, uint32_t from)
{
	const bool pulls = play->line.played == LINE;
	const uint32_t to = next(from, play->line.played, pulls);
	const uint32_t got = ns_of(to - from), asked = play->pulse_us * 1000;
	uint32_t longer;

	/* Two readings of an edge can be a sample apart. */
	if (from >= SAMPLES)
		return (fail("no pulse on the wire", play->pulse_us));
	if (got + ns_of(1) < asked)
		return (fail("a pulse too short, ns", got));
	if (got > asked + SLACK_NS + ns_of(1))
		return (fail("a pulse too long, ns", got));
	longer = got > asked ? got - asked : 0;
	if (longer < worst.pulse_least_ns)
		worst.pulse_least_ns = longer;
	most(&worst.pulse_most_ns, longer);
	return (true);
}

/* Each time of the reply is what the wire had, and none is left out. */
static bool
judge_times(const play_t *play, uint32_t from)
{
	const uint32_t within = SMLM_RP2_TURN_US * 1000u / ns_of(1);
	uint32_t at = from, count = 0;
	bool high = false;

	for (; count < seen.reply.count; count++) {
		const uint32_t to = next(at, LINE, !high);
		const uint32_t had = ns_of(to - at),
		    got = room[1 + count] * 1000u;
		const uint32_t off = got > had ? got - had : had - got;

		if (off > SLACK_NS + ns_of(1)) {
			(void)fail("the place of a wrong time", count);
			(void)fail("on the wire, ns", had);
			return (fail("in the reply, ns", got));
		}
		most(&worst.time_ns, off);
		at = to;
		high = !high;
	}
	if (count < play->count && at < SAMPLES &&
	    next(at, LINE, !high) + SLACK_NS / ns_of(1) + 1 < from + within)
		return (fail("a time left out, behind", count));
	return (true);
}

static bool
at_rest(void)
{
	return ((pio1_hw->ctrl & PIO_CTRL_SM_ENABLE_BITS) == 0 &&
	    pio1_hw->flevel == 0 && pio1_hw->irq == 0 && !recorder_block_carries() &&
	    (nvic_hw->iser & 1u << PIO1_IRQ_0) == 0 &&
	    (sio_hw->gpio_in >> TRIGGER & 1u) == 0);
}

/* What the turn's end found, by the microsecond of the turn at which it did. */
static bool
judge_end(const play_t *play, uint32_t lasts, uint32_t took)
{
	worst.turns++;
	most(&worst.cycles, seen.cycles);
	if (!at_rest())
		return (fail("at work behind the report", pio1_hw->ctrl));
	if (seen.cycles > END_CYCLES)
		return (fail("cycles of the end", seen.cycles));
	if (sampler_waited)
		return (fail("samples are missing", 0));
	if (seen.ends != 1 || seen.reply.lost || seen.reply.count > play->count)
		return (fail("ended, lost or too many", seen.reply.count));
	if (room[0] != GUARD || room[1 + play->count] != GUARD)
		return (fail("written past the room", room[1 + play->count]));
	/* The processor's part takes the time that it takes. */
	if (play->masked_us > 0 || play->plays_part)
		return (true);
	if (took + 5 < lasts || took > lasts + END_US)
		return (fail("a turn's length at the report, us", took));
	most(&worst.report_us, took);
	return (true);
}

/* A turn, whose reply is held to what the samples say was on the wire. */
static bool
played(const play_t *play)
{
	const uint32_t lasts = play->ends_us > 0 ? play->ends_us : SMLM_RP2_TURN_US;
	const smlm_rp2_turn_t turn = { .line = play->line,
	    .pulse_us = play->pulse_us, .count = play->count, .times = room + 1 };
	uint64_t began;
	uint32_t from;

	for (uint32_t i = 0; i < COUNT(room); i++)
		room[i] = GUARD;
	smlm_rp2_recorder_configure(play->line);
	/* The pad's pull-up has raised it by then. */
	for (began = smlm_rp2_now_us(); smlm_rp2_now_us() < began + SETTLES_US;)
		continue;
	if (wire_count > 0)
		player_start();
	seen.ends = 0;
	sampler_start(lasts + 200);
	/* No handler comes between the start and the reading of its time. */
	smlm_port_test_mask();
	smlm_rp2_recorder_start(&turn);
	began = smlm_rp2_now_us();
	if (play->masked_us == 0)
		smlm_port_test_unmask();
	if (play->plays_part)
		sensor();
	while (smlm_rp2_now_us() < began + play->masked_us)
		continue;
	smlm_port_test_unmask();
	for (uint32_t pass = 1; seen.ends == 0; pass++) {
		work(pass);
		if (smlm_rp2_now_us() > began + 1000000)
			return (fail("a turn without an end", 0));
	}
	while (sampler_runs())
		work(0);
	from = play->line.played == LINE ? next(0, LINE, false) :
	    next(0, TRIGGER, true);
	return (judge_end(play, lasts, (uint32_t)(seen.at - began)) &&
	    judge_pulse(play, from) &&
	    (play->blurred || judge_times(play, from)));
}

/* ------------------------------------------------------------------- the cases */

/* A line that nothing is wired to answers its own pulse. */
static bool
alone(void)
{
	static const uint32_t pulses[] = { 1, 10, 100, 2000, 20000,
	    SMLM_RP2_PULSE_MAX_US };

	wire_count = 0;
	for (uint32_t i = 0; i < COUNT(pulses); i++) {
		const play_t play = { .line = answers_itself,
		    .pulse_us = pulses[i], .count = ROOM };

		if (!played(&play) || seen.reply.count != 1)
			return (fail("a line alone, the pulse", pulses[i]));
	}
	return (true);
}

/* The echo of a distance, and one still under way at the trigger. */
static bool
echo(uint32_t masked_us)
{
	static const uint32_t echoes[] = { 116, 5800, 23200, 38000 };

	for (uint32_t i = 0; i < COUNT(echoes); i++) {
		const play_t play = { .line = has_trigger, .pulse_us = 10,
		    .count = 2, .masked_us = masked_us,
		    .ends_us = 460 + echoes[i] };

		wire_count = 0;
		then(false, 460000);
		then(true, echoes[i] * 1000);
		then(false, 1000);
		if (!played(&play) || seen.reply.count != 2)
			return (fail("an echo, us", echoes[i]));
	}
	return (true);
}

/* Every stretch of 10 us, for a whole reply. */
static bool
stretches(uint32_t masked_us)
{
	const play_t play = { .line = has_trigger, .pulse_us = 10, .count = ROOM,
	    .masked_us = masked_us, .ends_us = 20 + (ROOM - 1) * 10 };

	wire_count = 0;
	then(false, 20000);
	for (uint32_t i = 1; i <= ROOM; i++)
		then(i % 2 == 1, 10000);
	return ((played(&play) && seen.reply.count == ROOM) ||
	    fail("stretches of 10 us", seen.reply.count));
}

/* A change just before the turn's time is in the reply, and one just behind is not. */
static bool
cut(uint32_t masked_us)
{
	const play_t play = { .line = has_trigger, .pulse_us = 10, .count = ROOM,
	    .masked_us = masked_us };

	wire_count = 0;
	then(false, 30000000);
	then(true, (SMLM_RP2_TURN_US - 30000 - 4) * 1000);
	then(false, 7000);
	for (uint32_t i = 0; i < 20; i++)
		then(i % 2 == 0, 10000);
	return ((played(&play) && seen.reply.count == 2) ||
	    fail("changes at the turn's time", seen.reply.count));
}

/* A wire that stands still, and one that changes at every look and faster. */
static bool
wires(uint32_t masked_us)
{
	static const uint32_t halves[] = { 1000, 300, 80 };
	play_t play = { .line = has_trigger, .pulse_us = 10, .count = ROOM,
	    .masked_us = masked_us };

	for (uint32_t high = 0; high < 2; high++) {
		wire_count = 0;
		then(high != 0, 1000);
		if (!played(&play) || seen.reply.count != high ||
		    (high != 0 && room[1] != 0))
			return (fail("a wire that stands still", high));
	}
	for (uint32_t i = 0; i < COUNT(halves); i++) {
		wire_count = 0;
		for (uint32_t change = 0; change < COUNT(wire); change++)
			then(change % 2 == 1, halves[i]);
		/* The faster ones are over before so many of their changes are seen. */
		play.ends_us = i == 0 ? ROOM : 0;
		play.blurred = i > 0;
		if (!played(&play))
			return (fail("a restless wire, half a period, ns",
			    halves[i]));
	}
	return (true);
}

static bool
sensor_answers(void)
{
	const play_t play = { .line = answers_itself, .pulse_us = 2000,
	    .count = ROOM, .ends_us = 10000, .plays_part = true };

	wire_count = 0;
	return ((played(&play) && seen.reply.count == ROOM) ||
	    fail("a sensor's answer", seen.reply.count));
}

/* The cases of the wire, each handler as late as stated. */
static bool
every_wire(uint32_t masked_us)
{
	return (echo(masked_us) && stretches(masked_us) && cut(masked_us) &&
	    wires(masked_us));
}

static bool
beside_others(void)
{
	bool ok = true;

	load_begin();
	for (uint32_t round = 0; ok && round < 3; round++)
		ok = every_wire(0) && alone() && sensor_answers();
	load_end();
	smlm_port_test_value("beside", "frames", load.frames);
	smlm_port_test_value("beside", "lines", load.lines);
	return (ok && ((load.frames > 0 && load.lines > 0) ||
	    fail("nothing worked beside it", load.frames)));
}

static void
figures(void)
{
	smlm_port_test_value("board_recorder", "turns", worst.turns);
	smlm_port_test_value("board_recorder", "a time off by at most, ns",
	    worst.time_ns);
	smlm_port_test_value("board_recorder", "a pulse longer by at least, ns",
	    worst.pulse_least_ns);
	smlm_port_test_value("board_recorder", "a pulse longer by at most, ns",
	    worst.pulse_most_ns);
	smlm_port_test_value("board_recorder", "longest turn at its report, us",
	    worst.report_us);
	smlm_port_test_value("board_recorder", "most cycles of the end",
	    worst.cycles);
}

bool
smlm_port_test_run(void)
{
	bool ok;

	unreset_block_wait(RESETS_RESET_PIO0_BITS | RESETS_RESET_PIO1_BITS |
	    RESETS_RESET_DMA_BITS);
	systick_hw->rvr = M0PLUS_SYST_RVR_BITS;
	systick_hw->csr = M0PLUS_SYST_CSR_CLKSOURCE_BITS |
	    M0PLUS_SYST_CSR_ENABLE_BITS;
	ok = smlm_port_test_report("a line alone", alone());
	ok = ok && smlm_port_test_report("a sensor", sensor_answers());
	ok = ok && smlm_port_test_report("a trigger", every_wire(0));
	/* Behind the end of every turn, the longest ones' by a few milliseconds. */
	ok = ok && smlm_port_test_report("a late handler", every_wire(70000));
	ok = ok && smlm_port_test_report("beside", beside_others());
	figures();
	return (ok);
}

void
smlm_port_test_device_irq(void)
{
	smlm_port_test_device_off();
}
