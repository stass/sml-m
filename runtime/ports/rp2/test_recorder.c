/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses on the board, by the entry of its table and the kind's
 * operations, with nothing wired to it (port_test.h), or, with SMLM_RP2_RECORDER_WIRE, a
 * wire from GP0 to GP1 for one case more.  It takes a Pico or a Pico 2, or, with
 * SMLM_RP2_RECORDER_PANEL, an Interstate 75 W, whose panel is refreshed from before the
 * first case to the port's quiesce.
 * The first programmable I/O block, which the recorder leaves alone, has the other
 * side: one state machine samples the recorder's two pads into memory, so that every
 * time and every pulse is held to what was on the wire; and another plays a wire on
 * the pad that is listened to, from the moment at which the trigger rises.  On a line
 * that pulses its own pad the processor plays the part: by the pad's overrides, which
 * stand before all that the recorder does to it, or by the pad at the other end of a wire,
 * so that two outputs share it, each of which pulls it low or lets go.  Of such a line's
 * pad the test reads all the while what the chip drives it to, which is never high.
 *
 * The cases run with the recorder alone, with its handler delayed, and beside a strip's
 * frames, the SPI bus's rooms at its fastest clock where the board has one, a console that
 * writes and a DMA channel that never pauses.  While the processor plays a part itself, it
 * writes nothing and begins no further frame or room.  Then the port is quiesced in the
 * middle of a turn.  Each case goes on behind one that failed, and says its worst figures.
 */

#include <stdint.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/regs/dreq.h"
#include "hardware/resets.h"
#include "hardware/structs/dma.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/pio.h"
#ifndef __riscv
#include "hardware/structs/systick.h"
#include "pico/platform/cpu_regs.h"
#endif

#include "board.h"
#include "core.h"
#include "dma_channels.h"
#include "generator.h"
#include "port_test.h"
#include "recorder.h"
#include "recorder_block.h"
#include "rp2.h"
#include "smlm_kinds.h"
#include "spi_pads.h"
#include "state_machine.h"
#include "unit_turn.h"
#ifdef SMLM_RP2_RECORDER_PANEL
#include "panel.h"
#endif

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/*
 * The pads, with nothing wired to them: the line and the trigger next to it, which one
 * instruction samples, and the strip's.  The SPI bus has those of the board's table, and
 * its part the select GP17.  On the Interstate 75 W, whose panel has the first pads and
 * which has no such bus, the two are the contacts of its connector, and the strip's first
 * pixel is the board's own color LED, dark as every pixel is.
 */
#ifndef SMLM_RP2_RECORDER_PANEL
enum { STRIP_PAD = 0, LINE = 2, TRIGGER = 3 };
#define	LINE_PRINTED	"GP2"
#define	TRIGGER_PRINTED	"GP3"
static const bool board_has_bus = true;
enum { COPY_US = 0 };
#else
enum { STRIP_PAD = 18, LINE = 20, TRIGGER = 21 };
#define	LINE_PRINTED	"SDA"
#define	TRIGGER_PRINTED	"SCL"
static const bool board_has_bus = false;
/*
 * The most that the copy of a picture takes, which the panel's handler makes behind a show.
 * The recorder's has the same priority, so a report waits for it.
 */
enum { COPY_US = 200 };
#endif
#define	SELECT		"GP17"

/* The wire of the one case that has one, which runs before the strip has its pad. */
#ifdef SMLM_RP2_RECORDER_WIRE
static const bool board_has_wire = true;
#else
static const bool board_has_wire = false;
#endif
enum { PART_PAD = 0, WIRED_LINE = 1 };
static const char *const printed[] = { [WIRED_LINE] = "GP1", [LINE] = LINE_PRINTED,
	[TRIGGER] = TRIGGER_PRINTED };

/*
 * The machines past the color LEDs' and the channels past every driver's, and the
 * programs' places at the end of the block's memory, past the color LEDs'.
 */
enum { SAMPLER = SMLM_RP2_GENERATORS, PLAYER };
enum { STEADY_CHANNEL = SMLM_RP2_CHANNELS, PLAYER_CHANNEL, SAMPLER_CHANNEL };
enum { PLAYER_WAITS = 27, PLAYER_LEVEL = 28, PLAYER_HOLDS = 30, SAMPLE = 31 };

/*
 * The chip's clock, and the shortest time that is whole both in cycles of it and in
 * nanoseconds: a turn's length times either count of it stays within a word.
 */
enum {
	CLOCK_MHZ = SYS_CLK_HZ / 1000000,
	WHOLE_CYCLES = CLOCK_MHZ / 25,
	WHOLE_NS = 1000 / 25
};
static_assert(WHOLE_CYCLES * 25 == CLOCK_MHZ, "a clock of so many cycles");

enum {
	ROOM = SMLM_PULSE_TIMES,
	GUARD = 0xa5a5,
	GUARD_BYTE = 0xa5,
	SAMPLES_IN_WORD = 16,
	WORDS = 8192,
	SAMPLES = WORDS * SAMPLES_IN_WORD,
	SLACK_NS = 1000 * SMLM_PULSE_SLACK,	/* what the recorder owes */
	END_US = 200 + COPY_US,		/* the most from a turn's time to its report */
	/* By when every turn has ended; behind it the port's feed forces the reset. */
	NEVER_US = SMLM_RP2_TURN_STANDS_US / 2,
	EDGE_US = 50000,		/* by when a pulse of the sensor's has an edge */
	END_CYCLES = 100 * CLOCK_MHZ,	/* the most that the thread is held up */
	SETTLES_US = 30,
	STRIP_PIXELS = 60,
	SPI_COUNT = SMLM_RP2_SPI_ROOM,
	/* What is at work beside the recorder does at least so much. */
	LEAST_FRAMES = 200,
	LEAST_ROOMS = 2000,
	LEAST_PICTURES = 50,
	LEAST_LOOKS = 20		/* at the panel, in the whole test */
};
static_assert(SAMPLER_CHANNEL < NUM_DMA_CHANNELS, "channels for the test");

/*
 * A line's pads: the one that is listened to, the pulse's, which may be the same, and the
 * one by which the processor plays the part of a line that pulses its own.
 */
typedef struct pads {
	uint32_t	heard, played, part;
} pads_t;
static const pads_t answers_itself = { .heard = LINE, .played = LINE, .part = LINE };
static const pads_t has_trigger = { .heard = LINE, .played = TRIGGER, .part = LINE };
static const pads_t has_wire = { .heard = WIRED_LINE, .played = WIRED_LINE,
	.part = PART_PAD };

static uint32_t samples[WORDS];
static uint32_t cycles_of_sample;
static uint32_t sampled = LINE;		/* the first of the two pads */

/* The wire that the player plays, a word for each level: the level, then its cycles. */
static uint32_t wire[2 * ROOM];
static uint32_t wire_count;

/* What was found of the turn at its report, and the longest that the thread stood. */
static struct {
	struct {
		uint32_t	count;
		bool		lost;
	} reply;
	uint32_t		cycles;
} seen;

/* The place that an engine would reserve for a line, between two words of another's. */
static struct {
	uint32_t		before;
	alignas(SMLM_ARENA_ALIGN) smlm_pulse_line_t line;
	uint32_t		behind;
} place;
static uint16_t *const room = place.line.room;

extern const smlm_board_t smlm_board;
static const smlm_device_t *recorder;

/* The worst of a case's turns. */
static struct {
	uint32_t	compared;	/* the times held to the wire */
	uint32_t	time_ns;	/* a time from what was on the wire */
	uint32_t	pulse_least_ns;	/* a pulse longer than was asked for */
	uint32_t	pulse_most_ns;
	uint32_t	report_us;	/* a turn's length at the report */
	uint32_t	cycles;		/* the thread held up, with nothing beside */
	uint32_t	turns;
} worst;

/* What works beside the recorder, and what it has done. */
static struct {
	bool		on;
	bool		exchanging;	/* a room is on the SPI bus */
	uint32_t	frames;
	uint32_t	pictures;	/* of the panel */
	uint32_t	rooms;
	uint32_t	lines;
} load;

/* The sampler waited for its channel, so that samples are missing. */
static bool sampler_waited;

/* The chip drove a line's own pad high, against which a part that pulls low is a short. */
static bool driven_high;

static bool
fail(const char *what, uint32_t value)
{
	return (smlm_port_test_fail("board_recorder", what, value));
}

static void
most(uint32_t *kept, uint32_t value)
{
	if (value > *kept)
		*kept = value;
}

/* The nanoseconds of so many cycles, and the cycles of so many nanoseconds. */
static uint32_t
ns_of_cycles(uint32_t cycles)
{
	return (cycles * WHOLE_NS / WHOLE_CYCLES);
}

static uint32_t
cycles_of_ns(uint32_t ns)
{
	return (ns * WHOLE_CYCLES / WHOLE_NS);
}

/* The core's count of cycles, which goes up and has so many bits. */
#ifndef __riscv
#define	COUNTED		ARM_CPU_PREFIXED(SYST_CVR_BITS)
static void
count_begin(void)
{
	systick_hw->rvr = ARM_CPU_PREFIXED(SYST_RVR_BITS);
	systick_hw->csr = ARM_CPU_PREFIXED(SYST_CSR_CLKSOURCE_BITS) |
	    ARM_CPU_PREFIXED(SYST_CSR_ENABLE_BITS);
}

static uint32_t
counted(void)
{
	return (COUNTED - systick_hw->cvr);
}
#else
#define	COUNTED		UINT32_MAX
/* The port's start lets it count. */
static void
count_begin(void)
{
}

static uint32_t
counted(void)
{
	return (smlm_hazard3_read(RVCSR_MCYCLE_OFFSET));
}
#endif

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
	cycles_of_sample = us * CLOCK_MHZ / SAMPLES + 1;
	pio0_hw->instr_mem[SAMPLE] = IN(PINS, 2);
	machine->clkdiv = cycles_of_sample << PIO_SM0_CLKDIV_INT_LSB;
	machine->execctrl = SAMPLE << PIO_SM0_EXECCTRL_WRAP_TOP_LSB |
	    SAMPLE << PIO_SM0_EXECCTRL_WRAP_BOTTOM_LSB;
	machine->shiftctrl = PIO_SM0_SHIFTCTRL_AUTOPUSH_BITS |
	    PIO_SM0_SHIFTCTRL_IN_SHIFTDIR_BITS;
	machine->pinctrl = sampled << PIO_SM0_PINCTRL_IN_BASE_LSB;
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
		wire[wire_count++] = (cycles_of_ns(ns) - 3) << 1 | (high ? 1 : 0);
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

/* The places that an engine would reserve for the strip and for the part on the bus. */
alignas(smlm_rp2_place_t) static uint8_t strip_place[sizeof(smlm_rp2_place_t) +
    STRIP_PIXELS * sizeof(uint32_t)];
alignas(SMLM_ARENA_ALIGN) static uint8_t spi_place[sizeof(smlm_spi_part_t) + SPI_COUNT];

static const smlm_device_t *bus;

/*
 * These three are out of line, since the stack's bound knows by their names what they
 * call through the drivers' tables.
 */
[[gnu::noinline]] static bool
call_strip(void *of, uint32_t operation, uint32_t first, uint32_t second)
{
	return (smlm_color_led_calls[operation](of, first, second, 0) == 0);
}

/* A whole room out, and one back. */
[[gnu::noinline]] static bool
spi_test_begin(void)
{
	const smlm_scope_t *const scope =
	    &smlm_spi_scopes[SMLM_KINDS_OPERATION_Spi_device_exchange];
	smlm_lent_t lent = { 0 };

	if (scope->open(spi_place, SPI_COUNT, 0, 0, &lent) != 0)
		return (false);
	scope->close(spi_place, SPI_COUNT);
	return (true);
}

[[gnu::noinline]] static bool
spi_test_take(void)
{
	const smlm_scope_t *const scope =
	    &smlm_spi_scopes[SMLM_KINDS_OPERATION_Spi_device_answer];
	smlm_lent_t lent = { 0 };

	if (scope->open(spi_place, 0, 0, 0, &lent) != 0)
		return (false);
	scope->close(spi_place, 0);
	return (true);
}

#ifdef SMLM_RP2_RECORDER_PANEL
/*
 * The panel, whose picture is one dim pixel.  A picture that follows has it at the next
 * place, so that to draw one holds the thread up for no longer than a look at the recorder.
 */
SMLM_RP2350_OWN_PANEL(panel);
static const smlm_device_t panel_entry[] = {
	SMLM_HUB75_ENTRY(0, "HUB75", SMLM_PANEL_DARK, panel)
};
static smlm_hub75_place_t panel_place;
static uint32_t looks;
static bool panel_stood;

/* Whether the frame was the program's; one that is not is left as it is. */
static bool
draw(uint32_t pixel, uint32_t color)
{
	return (call_strip(&panel_place, SMLM_KINDS_OPERATION_ColorLed_strip_set, pixel,
	    color));
}

/* The next picture, unless the last one is still on its way. */
static bool
panel_show(void)
{
	enum { DIM = 0x100000 };
	static uint32_t pixel;

	if (panel_stood || !draw(pixel, 0))
		return (false);
	pixel = (pixel + 1) % SMLM_HUB75_PIXELS;
	return (draw(pixel, DIM) && call_strip(&panel_place,
	    SMLM_KINDS_OPERATION_ColorLed_strip_show, 0, 0));
}

/*
 * The picture is proven to be sent, upon which the panel's handler gives the program's
 * frame a copy of it: the longest that the thread stands until then is that copy, for which
 * every handler of its priority waits.
 */
static bool
panel_settle(void)
{
	enum { SETTLED_US = 100000 };	/* longer than the few refreshes that it takes */
	const uint64_t until = smlm_rp2_now_us() + SETTLED_US;
	uint32_t stood = 0, before = counted();

	while (!draw(0, 0)) {
		const uint32_t now = counted();

		most(&stood, (now - before) & COUNTED);
		before = now;
		if (smlm_rp2_now_us() > until)
			return (fail("a picture that is never proven", 0));
	}
	most(&stood, (counted() - before) & COUNTED);
	smlm_port_test_value("board_recorder", "cycles that a picture's copy takes", stood);
	return (stood <= COPY_US * CLOCK_MHZ || fail("a copy too long", stood));
}

static bool
panel_begin(void)
{
	static const int64_t parameters[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_rbg,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = SMLM_HUB75_PIXELS };

	smlm_color_led_configure(panel_entry[0].state, NULL, &panel_place, parameters,
	    NULL, SMLM_KINDS_END_ColorLed_strip_off);
	return ((panel_show() || fail("no picture on the panel", 0)) && panel_settle());
}

/*
 * A look, now and then, at whether the panel's list goes round.  One that stands has left a
 * row lit, so the panel is then turned dark.
 */
static void
panel_look(void)
{
	enum { LOOK_US = 100000 };	/* longer than a refresh */
	static uint64_t looked;
	const uint64_t now = smlm_rp2_now_us();

	if (panel_stood || now - looked < LOOK_US)
		return;
	looked = now;
	looks++;
	if (smlm_hub75_look(&panel_panel))
		return;
	smlm_hub75_dark();
	panel_stood = !fail("the panel stood still, at the look", looks);
}

/* The panel's program ends, before the port is quiesced. */
static void
panel_end(void)
{
	smlm_color_led_reset(&panel_place, SMLM_KINDS_END_ColorLed_strip_off);
}

/* What the looks have found.  Nobody looks any more. */
static bool
panel_judge(void)
{
	smlm_hub75_dark();
	smlm_port_test_value("board_recorder", "looks at a panel that is refreshed", looks);
	return (!panel_stood && (looks >= LEAST_LOOKS || fail("too few looks", looks)) &&
	    (load.pictures >= LEAST_PICTURES || fail("too few pictures", load.pictures)));
}
#else
/* A board without a panel. */
static bool panel_show(void) { return (false); }
static bool panel_begin(void) { return (true); }
static void panel_look(void) { }
static void panel_end(void) { }
static bool panel_judge(void) { return (true); }
#endif

/* The RISC-V core's library has no comparison of texts. */
static bool
same(const char *a, const char *b)
{
	while (*a != '\0' && *a == *b) {
		a++;
		b++;
	}
	return (*a == *b);
}

/* The entry of this kind and name, by its place in the board's table. */
static uint32_t
entry(uint32_t kind, const char *name)
{
	uint32_t i = 0;

	while (i < smlm_board.device_count &&
	    (smlm_board.devices[i].kind != &smlm_kinds_table[kind] ||
	    !same(smlm_board.devices[i].name, name)))
		i++;
	return (i);
}

/* The one part of the bus, at the fastest clock.  Nothing is on the bus yet. */
static bool
spi_begin(void)
{
	const uint32_t at = entry(SMLM_KINDS_KIND_Spi_device, "SPI"),
	    select = entry(SMLM_KINDS_KIND_Pin_output, SELECT);
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Spi_device] = {
		[SMLM_KINDS_PARAMETER_Spi_device_mode] = 0,
		[SMLM_KINDS_PARAMETER_Spi_device_rate] = SMLM_RP2_SPI_FASTEST,
		[SMLM_KINDS_PARAMETER_Spi_device_select] = select };

	if (at == smlm_board.device_count || select == smlm_board.device_count)
		return (fail("a board without the bus", at));
	bus = &smlm_board.devices[at];
	smlm_spi_configure(bus->state, &bus->ready[0], spi_place, parameters, NULL,
	    SMLM_KINDS_END_Spi_device_finish);
	return (true);
}

/* The next room, once the last is back. */
static void
spi_go_on(void)
{
	volatile typeof(bus->ready->signaled) *signaled;

	if (!board_has_bus)
		return;
	signaled = &bus->ready[0].signaled;
	if (load.exchanging) {
		if (*signaled == 0)
			return;
		*signaled = 0;
		load.rooms += spi_test_take();
	}
	load.exchanging = load.on && spi_test_begin();
}

/* The strip's program goes to its block before any other machine of it runs. */
static bool
load_begin(void)
{
	static const int64_t parameters[SMLM_KINDS_PARAMETERS_ColorLed_strip] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_default,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = STRIP_PIXELS };
	/*
	 * No atomic word may share the sixteen bytes that this channel writes without end: by
	 * the RP2350's monitor of exclusive accesses each write there undoes a core's atomic
	 * exchange, which a RISC-V core then tries again for ever.
	 */
	alignas(16) static uint32_t to[4];
	static uint32_t from;
	dma_channel_hw_t *const channel = &dma_hw->ch[STEADY_CHANNEL];

	machine_stop(SAMPLER, SAMPLER_CHANNEL);
	machine_stop(PLAYER, PLAYER_CHANNEL);
	smlm_color_led_configure(&strip, NULL, strip_place, parameters, NULL,
	    SMLM_KINDS_END_ColorLed_strip_hold);
	channel->read_addr = (uint32_t)(uintptr_t)&from;
	channel->write_addr = (uint32_t)(uintptr_t)to;
	/* As many as the register takes, or, by the RP2350's modes, without an end. */
	channel->transfer_count = UINT32_MAX;
	channel->ctrl_trig = DREQ_FORCE << DMA_CH0_CTRL_TRIG_TREQ_SEL_LSB |
	    STEADY_CHANNEL << DMA_CH0_CTRL_TRIG_CHAIN_TO_LSB |
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_VALUE_SIZE_WORD <<
	    DMA_CH0_CTRL_TRIG_DATA_SIZE_LSB | DMA_CH0_CTRL_TRIG_EN_BITS;
	load.on = !board_has_bus || spi_begin();
	return (load.on);
}

/* What is under way comes to its end. */
static void
load_end(void)
{
	const uint64_t until = smlm_rp2_now_us() + 10000;

	load.on = false;
	channel_stop(STEADY_CHANNEL);
	while (smlm_rp2_now_us() < until) {
		smlm_port_test_pass();
		if (load.exchanging)
			spi_go_on();
	}
}

/*
 * While a turn is under way: the next frame, picture and room at once, and a line at
 * first and then.
 */
static void
work(uint32_t pass)
{
	smlm_port_test_pass();
	panel_look();
	if (!load.on)
		return;
	load.frames += call_strip(strip_place,
	    SMLM_KINDS_OPERATION_ColorLed_strip_show, 0, 0);
	load.pictures += panel_show();
	spi_go_on();
	if (pass % 20000 == 1) {
		smlm_port_test_say("board_recorder: the console is at work");
		load.lines++;
	}
}

/* ------------------------------------------------- the part that the processor plays */

static void
stay(uint32_t us)
{
	const uint64_t until = smlm_rp2_now_us() + us;

	while (smlm_rp2_now_us() < until)
		continue;
}

/* The part of a line that pulses its own pad pulls the wire low, or lets it go. */
static void
part(const pads_t *pads, bool pulls, uint32_t us)
{
	if (pads->part == pads->heard) {
		const uint32_t whose = io_bank0_hw->io[pads->part].ctrl &
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_BITS;

		io_bank0_hw->io[pads->part].ctrl = whose | (pulls ?
		    IO_BANK0_GPIO0_CTRL_OUTOVER_VALUE_LOW <<
		    IO_BANK0_GPIO0_CTRL_OUTOVER_LSB |
		    IO_BANK0_GPIO0_CTRL_OEOVER_VALUE_ENABLE <<
		    IO_BANK0_GPIO0_CTRL_OEOVER_LSB : 0);
	} else if (pulls) {
		smlm_chip_drive_pad(pads->part);
	} else {
		smlm_chip_leave_pad(pads->part);
	}
	stay(us);
}

/* The level of a pad's wire. */
static bool
is_high(uint32_t pad)
{
	return ((sio_hw->gpio_in >> pad & 1u) != 0);
}

/* What the chip's own output does to a line's own pad, the part's pull included. */
static void
watch_drive(const pads_t *pads)
{
	const uint32_t both = IO_BANK0_GPIO0_STATUS_OUTTOPAD_BITS |
	    IO_BANK0_GPIO0_STATUS_OETOPAD_BITS;

	if (pads->played == pads->heard)
		driven_high |= (io_bank0_hw->io[pads->heard].status & both) == both;
}

/* Waits until the line has the level, for as long as the pulse can take. */
static bool
becomes(const pads_t *pads, bool high)
{
	const uint64_t until = smlm_rp2_now_us() + EDGE_US;

	while (is_high(pads->heard) != high) {
		watch_drive(pads);
		if (smlm_rp2_now_us() > until)
			return (fail("no edge of the pulse, to", high));
	}
	return (true);
}

/* A sensor's 40 bits, behind the end of the pulse, with a low behind the last or none. */
static bool
sensor(const pads_t *pads, bool ends_low)
{
	const uint32_t bits[2] = { 0x8c02fd01, 0x8a000000 };

	if (!becomes(pads, false) || !becomes(pads, true))
		return (false);
	part(pads, false, 30);
	part(pads, true, 80);
	part(pads, false, 80);
	for (uint32_t i = 0; i < 40; i++) {
		part(pads, true, 50);
		part(pads, false, bits[i / 32] << i % 32 >> 31 != 0 ? 70 : 27);
	}
	if (ends_low)
		part(pads, true, 50);
	part(pads, false, 0);
	return (true);
}

/* ------------------------------------------------------------------- one turn */

/* What a turn is played with. */
typedef struct play {
	pads_t		line;
	uint32_t	pulse_us;
	uint32_t	count;
	uint32_t	masked_us;	/* the time from the start with no handler */
	uint32_t	ends_us;	/* what the turn lasts, or 0 for its whole time */
	enum { SILENT, WHOLE, NO_LOW_BEHIND, HELD_LOW } part;	/* the processor's */
	bool		blurred;	/* the wire changes faster than any look */
} play_t;

/* The level of a pad in a sample, both of which lie in one word. */
static bool
sample(uint32_t at, uint32_t pad)
{
	return ((samples[at / SAMPLES_IN_WORD] >>
	    (at % SAMPLES_IN_WORD * 2 + pad - sampled) & 1u) != 0);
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
	return (ns_of_cycles(count * cycles_of_sample));
}

static uint32_t
samples_of(uint32_t ns)
{
	return (cycles_of_ns(ns) / cycles_of_sample);
}

/* The pulse on its pad: never shorter than asked for, and at most the slack longer. */
static bool
judge_pulse(const play_t *play, uint32_t from)
{
	const bool pulls = play->line.played == play->line.heard;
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
	const uint32_t within = samples_of(SMLM_PULSE_TURN * 1000u);
	const uint32_t heard = play->line.heard;
	uint32_t at = from, count = 0;
	bool high = false;

	for (; count < seen.reply.count; count++) {
		const uint32_t to = next(at, heard, !high);
		const uint32_t had = ns_of(to - at),
		    got = room[count] * 1000u;
		const uint32_t off = got > had ? got - had : had - got;

		if (off > SLACK_NS + ns_of(1)) {
			(void)fail("the place of a wrong time", count);
			(void)fail("on the wire, ns", had);
			return (fail("in the reply, ns", got));
		}
		most(&worst.time_ns, off);
		worst.compared++;
		at = to;
		high = !high;
	}
	if (count < play->count && at < SAMPLES &&
	    next(at, heard, !high) + samples_of(SLACK_NS) + 1 < from + within)
		return (fail("a time left out, behind", count));
	return (true);
}

static bool
at_rest(const pads_t *pads)
{
	return ((RECORDER_BLOCK->ctrl & PIO_CTRL_SM_ENABLE_BITS) == 0 &&
	    RECORDER_BLOCK->flevel == 0 && RECORDER_BLOCK->irq == 0 &&
	    !recorder_block_carries() &&
	    !smlm_core_line_is_on(SMLM_CHIP_RECORDER_LINE) &&
	    (pads->played == pads->heard || !is_high(pads->played)));
}

/* A line on these pads, as a load configures it, which states no trigger of its own. */
static bool
line_begin(pads_t pads)
{
	const uint32_t at = entry(SMLM_KINDS_KIND_Pulse_line, "PULSES");
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Pulse_line] = {
		[SMLM_KINDS_PARAMETER_Pulse_line_line] =
		    entry(SMLM_KINDS_KIND_Pin_output, printed[pads.heard]),
		[SMLM_KINDS_PARAMETER_Pulse_line_trigger] = pads.played == pads.heard ?
		    SMLM_NONE : entry(SMLM_KINDS_KIND_Pin_output, printed[pads.played]) };

	if (at == smlm_board.device_count)
		return (fail("a board without the recorder", at));
	memset(&place, 0, sizeof(place));
	place.before = place.behind = GUARD;
	for (uint32_t i = 0; i < ROOM; i++)
		room[i] = GUARD;
	recorder = &smlm_board.devices[at];
	recorder->ready[0].signaled = 0;
	smlm_pulse_configure(recorder->state, &recorder->ready[0], &place.line,
	    parameters, NULL, SMLM_KINDS_END_Pulse_line_finish);
	/*
	 * The test reads a trigger's pad too, whose input the recorder has no use for.  The
	 * pad is driven throughout, so its level is left to no pull.
	 */
	hw_set_bits(&pads_bank0_hw->io[pads.played], PADS_BANK0_GPIO0_IE_BITS);
	return (true);
}

/* These two are out of line for the stack's bound, as those above. */
[[gnu::noinline]] static bool
pulse_test_begin(uint32_t pulse_us, uint32_t count)
{
	return (smlm_pulse_calls[SMLM_KINDS_OPERATION_Pulse_line_exchange](&place.line,
	    pulse_us, count, 0) == 0);
}

/* The outcome of the turn, whose times stay in the room. */
[[gnu::noinline]] static void
pulse_test_take(void)
{
	const smlm_scope_t *const scope =
	    &smlm_pulse_scopes[SMLM_KINDS_OPERATION_Pulse_line_answer];
	smlm_lent_t lent = { 0 };

	seen.reply.lost = scope->open(&place.line, 0, 0, 0, &lent) != 0;
	seen.reply.count = lent.length / (uint32_t)sizeof(room[0]);
	if (!seen.reply.lost)
		scope->close(&place.line, 0);
}

/* Whether the recorder has signaled the outcome, which it does once in a turn. */
static bool
reported(void)
{
	const volatile typeof(recorder->ready->signaled) *const signaled =
	    &recorder->ready[0].signaled;

	return (*signaled != 0);
}

/* What the turn's end found, by the microsecond of the turn at which it did. */
static bool
judge_end(const play_t *play, uint32_t lasts, uint32_t took)
{
	worst.turns++;
	most(&worst.cycles, seen.cycles);
	if (!at_rest(&play->line))
		return (fail("at work behind the report", RECORDER_BLOCK->ctrl));
	if (seen.cycles > END_CYCLES)
		return (fail("cycles that the thread stood", seen.cycles));
	if (sampler_waited)
		return (fail("samples are missing", 0));
	if (seen.reply.lost || seen.reply.count > play->count)
		return (fail("lost or too many", seen.reply.count));
	if (place.before != GUARD || place.behind != GUARD ||
	    (play->count < ROOM && room[play->count] != GUARD))
		return (fail("written past the room", play->count));
	/* The processor's part takes the time that it takes. */
	if (play->masked_us > 0 || play->part != SILENT)
		return (true);
	if (took + 5 < lasts || took > lasts + END_US)
		return (fail("a turn's length at the report, us", took));
	most(&worst.report_us, took);
	return (true);
}

/*
 * The thread until the report, and the time of that.  Alone it notes how long it stood
 * between two looks, which the handler of the end is part of.
 */
static uint64_t
await_report(const pads_t *pads, uint64_t began)
{
	uint32_t before = counted();
	bool told = false;

	for (uint32_t pass = 1; !reported(); pass++) {
		uint32_t now;

		work(pass);
		(void)sampler_runs();
		watch_drive(pads);
		if (!told && smlm_rp2_now_us() > began + NEVER_US)
			told = !fail("a turn without an end", 0);
		now = counted();
		if (!load.on && !told)
			most(&seen.cycles, (now - before) & COUNTED);
		before = now;
	}
	return (smlm_rp2_now_us());
}

/* A turn, whose reply is held to what the samples say was on the wire. */
static bool
played(const play_t *play)
{
	const uint32_t lasts = play->ends_us > 0 ? play->ends_us : SMLM_PULSE_TURN;
	uint64_t began, at;
	uint32_t from;
	bool answered = true;

	driven_high = false;
	if (!line_begin(play->line))
		return (false);
	watch_drive(&play->line);
	/* The pad's pull-up has raised it by then. */
	stay(SETTLES_US);
	if (play->part == HELD_LOW)
		part(&play->line, true, SETTLES_US);
	sampled = play->line.heard;
	if (wire_count > 0)
		player_start();
	seen.cycles = 0;
	sampler_start(lasts + 200);
	/* No handler comes between the start and the reading of its time. */
	smlm_port_test_mask();
	answered = pulse_test_begin(play->pulse_us, play->count);
	began = smlm_rp2_now_us();
	if (play->masked_us == 0)
		smlm_port_test_unmask();
	if (!answered)
		return (fail("an exchange refused", play->count));
	if (play->part == WHOLE || play->part == NO_LOW_BEHIND)
		answered = sensor(&play->line, play->part == WHOLE);
	while (smlm_rp2_now_us() < began + play->masked_us)
		(void)sampler_runs();
	smlm_port_test_unmask();
	at = await_report(&play->line, began);
	pulse_test_take();
	while (sampler_runs())
		work(0);
	from = next(0, play->line.played, play->line.played != play->line.heard);
	/* The pulse of a wire that is held low is not seen on it. */
	if (play->part == HELD_LOW)
		part(&play->line, false, 0);
	/* Such a wire never falls, so that nothing else of the turn is as it should be. */
	if (driven_high)
		return (fail("a line's own pad driven high, the pulse", play->pulse_us));
	return (answered && judge_end(play, lasts, (uint32_t)(at - began)) &&
	    (play->part == HELD_LOW || judge_pulse(play, from)) &&
	    (play->blurred || judge_times(play, from)));
}

/* ------------------------------------------------------------------- the cases */

/*
 * A line that nothing is wired to answers its own pulse, each of these whatever the others
 * gave: what the chip drives the pad to is not read within the shortest.
 */
static bool
alone(void)
{
	static const uint32_t pulses[] = { 1, 10, 100, 2000, 20000,
	    SMLM_PULSE_LONGEST };
	bool good = true;

	wire_count = 0;
	for (uint32_t i = 0; i < COUNT(pulses); i++) {
		const play_t play = { .line = answers_itself,
		    .pulse_us = pulses[i], .count = ROOM };

		if (!played(&play) || seen.reply.count != 1)
			good = fail("a line alone, the pulse", pulses[i]);
	}
	return (good);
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
	then(true, (SMLM_PULSE_TURN - 30000 - 4) * 1000);
	then(false, 7000);
	for (uint32_t i = 0; i < 20; i++)
		then(i % 2 == 0, 10000);
	return ((played(&play) && seen.reply.count == 2) ||
	    fail("changes at the turn's time", seen.reply.count));
}

/* A wire that stands still, low and then high. */
static bool
still(uint32_t masked_us)
{
	const play_t play = { .line = has_trigger, .pulse_us = 10, .count = ROOM,
	    .masked_us = masked_us };

	for (uint32_t high = 0; high < 2; high++) {
		wire_count = 0;
		then(high != 0, 1000);
		if (!played(&play) || seen.reply.count != high ||
		    (high != 0 && room[0] != 0))
			return (fail("a wire that stands still", high));
	}
	return (true);
}

/* A wire that changes at every look, and faster. */
static bool
restless(uint32_t masked_us)
{
	static const uint32_t halves[] = { 1000, 300, 80 };

	for (uint32_t i = 0; i < COUNT(halves); i++) {
		/* The faster ones are over before so many of their changes are seen. */
		const play_t play = { .line = has_trigger, .pulse_us = 10,
		    .count = ROOM, .masked_us = masked_us,
		    .ends_us = i == 0 ? ROOM : 0, .blurred = i > 0 };

		wire_count = 0;
		for (uint32_t change = 0; change < COUNT(wire); change++)
			then(change % 2 == 1, halves[i]);
		if (!played(&play))
			return (fail("a restless wire, half a period, ns",
			    halves[i]));
	}
	return (true);
}

/*
 * A sensor on the line's one wire: its whole answer; the same without the low behind the
 * last bit, whose time is then missing; and one that holds the wire low for good, of which
 * the reply has no time.
 */
static bool
sensor_answers(const pads_t *line)
{
	const play_t plays[] = {
		{ .line = *line, .pulse_us = 2000, .count = ROOM, .ends_us = 10000,
		    .part = WHOLE },
		{ .line = *line, .pulse_us = 2000, .count = ROOM,
		    .part = NO_LOW_BEHIND },
		{ .line = *line, .pulse_us = 2000, .count = ROOM, .part = HELD_LOW },
	};
	static const uint32_t counts[COUNT(plays)] = { ROOM, ROOM - 1, 0 };

	wire_count = 0;
	for (uint32_t i = 0; i < COUNT(plays); i++)
		if (!played(&plays[i]) || seen.reply.count != counts[i])
			return (fail("a sensor's answer", seen.reply.count));
	return (true);
}

/* Whether the part's pad takes the line's low with it and lets it rise. */
static bool
wire_is_there(void)
{
	bool fell;

	recorder_block_rest(PART_PAD, false);
	recorder_block_rest(WIRED_LINE, false);
	part(&has_wire, true, SETTLES_US);
	fell = !is_high(WIRED_LINE);
	part(&has_wire, false, SETTLES_US);
	return (fell && is_high(WIRED_LINE));
}

/*
 * The port is quiesced as a turn has just begun.  It is quiet once the turn has ended
 * and no sooner, and by then nothing writes the room any more, which would be another's.
 */
static bool
given_up(void)
{
	uint8_t *const bytes = (uint8_t *)&place;
	uint64_t began;
	bool good = true;

	wire_count = 0;
	then(false, 60000000);
	then(true, 1000);
	if (!line_begin(has_trigger))
		return (false);
	player_start();
	began = smlm_rp2_now_us();
	if (!pulse_test_begin(10, ROOM))
		return (fail("an exchange refused", ROOM));
	panel_end();
	smlm_port_test_quiesce();
	if (smlm_port_test_quiet())
		good = fail("quiet during a turn", 0);
	while (!smlm_port_test_quiet() || smlm_rp2_now_us() < began + SMLM_PULSE_TURN / 2) {
		smlm_port_test_pass();
		if (smlm_rp2_now_us() > began + NEVER_US)
			return (fail("a port that is never quiet", 0));
	}
	worst.report_us = (uint32_t)(smlm_rp2_now_us() - began);
	worst.turns = 1;
	if (!reported() || !at_rest(&has_trigger))
		return (fail("no end of a turn that was given up", 0));
	pulse_test_take();
	/* The memory is another's from here on. */
	memset(&place, GUARD_BYTE, sizeof(place));
	while (smlm_rp2_now_us() < began + 2 * SMLM_PULSE_TURN)
		smlm_port_test_pass();
	for (uint32_t i = 0; i < sizeof(place); i++)
		if (bytes[i] != GUARD_BYTE)
			return (fail("written behind the quiet, the byte", i));
	if (seen.reply.lost || seen.reply.count != 1)
		return (fail("a turn cut short, its times", seen.reply.count));
	if (worst.report_us < SMLM_PULSE_TURN ||
	    worst.report_us > SMLM_PULSE_TURN + END_US)
		return (fail("quiet early or late, us", worst.report_us));
	return (good);
}

/* -------------------------------------------------------- the cases and their lines */

/* Each case; those from ECHO on have the handler as late as stated. */
enum { ALONE, SENSOR, ECHO, STRETCHES, CUT, STILL, RESTLESS, CASES };
static const char *const names[CASES] = {
	[ALONE] = "a line alone", [SENSOR] = "a sensor", [ECHO] = "an echo",
	[STRETCHES] = "stretches of 10 us", [CUT] = "changes at the turn's time",
	[STILL] = "a still wire", [RESTLESS] = "a restless wire"
};

/*
 * Out of line for the stack's bound, which reads the table of this choice where the jump
 * by it stands beside it, and not in a loop that keeps the table's place on the stack.
 */
[[gnu::noinline]] static bool
hold(uint32_t number, uint32_t masked_us)
{
	switch (number) {
	case ALONE:
		return (alone());
	case SENSOR:
		return (sensor_answers(&answers_itself));
	case ECHO:
		return (echo(masked_us));
	case STRETCHES:
		return (stretches(masked_us));
	case CUT:
		return (cut(masked_us));
	case STILL:
		return (still(masked_us));
	default:
		return (restless(masked_us));
	}
}

/* A line of text, cut where it is full. */
typedef struct line {
	char		text[160];
	uint32_t	length;
} line_t;

static void
put(line_t *line, const char *text)
{
	while (*text != '\0' && line->length < sizeof(line->text) - 1)
		line->text[line->length++] = *text++;
	line->text[line->length] = '\0';
}

static void
put_figure(line_t *line, const char *before, uint32_t value)
{
	char digits[11];
	uint32_t at = sizeof(digits) - 1;

	digits[at] = '\0';
	do {
		digits[--at] = (char)('0' + value % 10);
		value /= 10;
	} while (value > 0);
	put(line, before);
	put(line, &digits[at]);
}

/*
 * A case's one line: when it ran, its verdict and the worst of its turns, each figure
 * where the case has measured it.
 */
static bool
say(const char *when, const char *name, bool ok)
{
	line_t line = { .length = 0 };

	put(&line, when);
	put(&line, name);
	put(&line, ok ? ": ok" : ": FAILED");
	put_figure(&line, ", turns ", worst.turns);
	if (worst.compared > 0)
		put_figure(&line, ", time off ns ", worst.time_ns);
	if (worst.pulse_least_ns <= worst.pulse_most_ns) {
		put_figure(&line, ", pulse longer ns ", worst.pulse_least_ns);
		put_figure(&line, " to ", worst.pulse_most_ns);
	}
	if (worst.report_us > 0)
		put_figure(&line, ", report us ", worst.report_us);
	if (worst.cycles > 0)
		put_figure(&line, ", the thread stood cycles ", worst.cycles);
	smlm_port_test_say(line.text);
	return (ok);
}

static void
forget_figures(void)
{
	memset(&worst, 0, sizeof(worst));
	worst.pulse_least_ns = UINT32_MAX;
}

/* The cases from first on, each as often as stated and whatever the others gave. */
static bool
every(const char *when, uint32_t first, uint32_t masked_us, uint32_t rounds)
{
	bool good = true;

	for (uint32_t number = first; number < CASES; number++) {
		bool ok = true;

		forget_figures();
		for (uint32_t i = 0; i < rounds; i++)
			ok = hold(number, masked_us) && ok;
		good = say(when, names[number], ok) && good;
	}
	return (good);
}

/* The sensor again on a pad of its own, so that two outputs share the wire. */
static bool
sensor_on_a_wire(void)
{
	forget_figures();
	return (say("", "a sensor on another pad", wire_is_there() ?
	    sensor_answers(&has_wire) : fail("no wire from GP0 to GP1", 0)));
}

static bool
beside_others(void)
{
	line_t line = { .length = 0 };
	bool good = load_begin();

	good = every("beside: ", 0, 0, 3) && good;
	load_end();
	put(&line, "beside: ");
	put_figure(&line, "frames ", load.frames);
	if (load.pictures > 0)
		put_figure(&line, ", pictures ", load.pictures);
	if (board_has_bus)
		put_figure(&line, ", rooms ", load.rooms);
	put_figure(&line, ", lines ", load.lines);
	smlm_port_test_say(line.text);
	if (load.frames < LEAST_FRAMES)
		good = fail("too few frames beside it", load.frames);
	if (board_has_bus && load.rooms < LEAST_ROOMS)
		good = fail("too few rooms beside it", load.rooms);
	if (load.lines == 0)
		good = fail("no line beside it", 0);
	return (good);
}

bool
smlm_port_test_run(void)
{
	bool good;

	unreset_block_wait(RESETS_RESET_PIO0_BITS | RESETS_RESET_DMA_BITS);
	count_begin();
	good = panel_begin();
	good = every("", ALONE, 0, 1) && good;
	if (board_has_wire)
		good = sensor_on_a_wire() && good;
	/* Behind the end of every turn, the longest ones' by a few milliseconds. */
	good = every("a late handler: ", ECHO, 70000, 1) && good;
	good = beside_others() && good;
	forget_figures();
	good = say("", "given up in a turn", given_up()) && good;
	good = panel_judge() && good;
	return (smlm_port_test_report("board_recorder", good));
}

void
smlm_port_test_device_irq(void)
{
	smlm_port_test_device_off();
}
