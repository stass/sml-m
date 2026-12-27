/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The test firmware of the panel on the Interstate 75 W: one fixed picture, sent again
 * and again by the chip's block (hub75_block.h) alone.
 *
 *   red                                       green
 *      a red diagonal from the top left
 *          to the bottom right, in steps of
 *              two columns and one row
 *   blue                    the diagonal's end alone
 *
 * Each of the three corners is a square of four by four.  The colors go by the wires of a panel
 * whose green and blue are exchanged, the order "rbg"; one with the usual wires has
 * them in each other's corner.
 *
 * The picture stands as soon as the board has started, with no word from the host, until
 * the run deadline and the watchdog's time after it.  The run of a host says what was
 * measured, shows two rows of dots, and leaves the panel dark.
 *
 * picture  as above.
 * picture_hang  the processor stops for good, with interrupts masked, after five
 *          seconds of the picture, which stands until the watchdog's reset.
 *
 * Little light: at most twelve LEDs of a pair of rows are lit at once, each in one color,
 * for eight clocks of the 66 that a pair takes.  A pair whose sending stopped while it was
 * lit is turned off by the look, or by the watchdog where the processor hangs too.
 */

#include <stdint.h>

#include "hardware/structs/dma.h"
#include "hardware/structs/pio.h"
#include "hardware/structs/resets.h"
#include "hardware/sync.h"

#include "core.h"
#include "hub75_block.h"
#include "panel_lines.h"
#include "rp2040.h"
#include "timer.h"

const uint64_t smlm_rp2040_run_deadline_us = SMLM_RP2040_RUN_DEADLINE_US;

enum {
	COLUMNS = SMLM_HUB75_COLUMNS,
	ROWS = SMLM_HUB75_ROWS,
	PAIRS = SMLM_HUB75_PAIRS,
	CLOCKS = SMLM_HUB75_CLOCKS,
	LATCHED = COLUMNS - 1,	/* the clock of the latch, the last column's */
	LIT = 8,		/* clocks, from the second on */
	CORNER = 4,		/* the side of a corner's square */
	CHANNELS = 2,		/* of the block */
};

/* The color lines of the upper half, by what this panel lights with each. */
enum { RED = SMLM_HUB75_RED, BLUE = SMLM_HUB75_GREEN, GREEN = SMLM_HUB75_BLUE };

/* One plane, for every place of the list. */
alignas(uint32_t) static uint16_t words[PAIRS][CLOCKS];
static smlm_hub75_list_t picture;

static uint32_t
color_at(uint32_t column, uint32_t row)
{
	const bool left = column < CORNER, right = column >= COLUMNS - CORNER;

	if (row < CORNER && (left || right))
		return (left ? RED : GREEN);
	if (row >= ROWS - CORNER && left)
		return (BLUE);
	return (column / 2 == row ? RED : 0);
}

/*
 * The LEDs show the pair before while a pair's columns are sent, and its address goes
 * out until the latch.
 */
static void
draw(void)
{
	for (uint32_t pair = 0; pair < PAIRS; pair++) {
		const uint32_t before = (pair + PAIRS - 1) % PAIRS;

		for (uint32_t clock = 0; clock < CLOCKS; clock++) {
			uint32_t word = (clock <= LATCHED ? before : pair) <<
			    SMLM_HUB75_ADDRESS_SHIFT;

			if (clock < COLUMNS)
				word |= color_at(clock, pair) |
				    color_at(clock, pair + PAIRS) << SMLM_HUB75_LOWER_SHIFT;
			if (clock == LATCHED)
				word |= SMLM_HUB75_LATCH;
			if (clock < 1 || clock >= 1 + LIT)
				word |= SMLM_HUB75_DARK;
			words[pair][clock] = (uint16_t)word;
		}
	}
	for (uint32_t place = 0; place < SMLM_HUB75_TRANSFERS; place++)
		smlm_hub75_block_plane(&picture, place, words[0]);
	smlm_hub75_block_link(&picture, &picture);
}

static void
wait_us(uint32_t time)
{
	const uint64_t from = smlm_rp2040_now_us();

	while (smlm_rp2040_now_us() - from < time)
		smlm_rp2040_feed();
}

/*
 * The look, an alarm of the timer that comes more often than a refresh ends: counts
 * the ends, gives the words the line at the first one that is known to be this
 * list's, and turns the panel dark for good once none has come for the time of
 * several.  It does nothing for the sending.
 */
#define	LOOK_US		5000u
#define	STALLED_US	50000u
#define	LOOK		(1u << SMLM_RP2040_ALARM_DEVICE)

static volatile uint32_t	ends;
static volatile uint32_t	end_us;		/* the counter's low word */
static volatile bool		lit;
static volatile bool		stalled;

void
smlm_rp2040_device_irq(void)
{
	const uint32_t now = SMLM_CHIP_TIMER->timerawl;
	smlm_hub75_end_t end;

	SMLM_CHIP_TIMER->intr = LOOK;
	SMLM_CHIP_TIMER->alarm[SMLM_RP2040_ALARM_DEVICE] = now + LOOK_US;
	if (stalled)
		return;
	end = smlm_hub75_block_ended(&picture);
	if (end != SMLM_HUB75_NO_END) {
		if (end == SMLM_HUB75_END_IN && !lit) {
			lit = true;
			smlm_hub75_block_light();
		}
		ends = ends + 1;
		end_us = now;
	} else if (now - end_us > STALLED_US) {
		stalled = true;
		smlm_hub75_block_dark();
	}
}

static void
look(bool on)
{
	const uint32_t line =
	    SMLM_RP2040_ALARM_LINE(SMLM_RP2040_ALARM_DEVICE);

	if (!on) {
		hw_clear_bits(&SMLM_CHIP_TIMER->inte, LOOK);
		smlm_core_line_off(line);
		return;
	}
	end_us = SMLM_CHIP_TIMER->timerawl;
	SMLM_CHIP_TIMER->alarm[SMLM_RP2040_ALARM_DEVICE] = end_us + LOOK_US;
	hw_set_bits(&SMLM_CHIP_TIMER->inte, LOOK);
	smlm_core_line_on(line);
}

#ifdef SMLM_RP2350_CASE_picture

#include "facts.h"

/*
 * The levels of the line that turns the LEDs off, with nothing driving it, against the
 * chip's pull each way: high against the pull down is the board holding the LEDs off.
 * The panel has no lit row then.
 */
static void
read_released(bool *against_down, bool *against_up)
{
	const uint32_t common = (SMLM_CHIP_PAD_REST & ~PADS_BANK0_GPIO0_PDE_BITS) |
	    PADS_BANK0_GPIO0_IE_BITS;
	io_rw_32 *const pad = &pads_bank0_hw->io[SMLM_PANEL_DARK];

	smlm_chip_leave_pad(SMLM_PANEL_DARK);
	*pad = common | PADS_BANK0_GPIO0_PDE_BITS;
	wait_us(1000);
	*against_down = (smlm_chip_pad_levels() >> SMLM_PANEL_DARK & 1) != 0;
	*pad = common | PADS_BANK0_GPIO0_PUE_BITS;
	wait_us(1000);
	*against_up = (smlm_chip_pad_levels() >> SMLM_PANEL_DARK & 1) != 0;
	smlm_panel_hold_dark();
}

/* That no clock waited for the DMA, and no word came to a full queue. */
#define	QUEUE_FAULTS							\
	(1u << PIO_FDEBUG_TXSTALL_LSB | 1u << PIO_FDEBUG_TXOVER_LSB)
static void
hold_queue(void)
{
	const uint32_t faults = pio1_hw->fdebug & QUEUE_FAULTS;

	hold("faults of the queue", faults, faults == 0);
}

/* The minute, by the refreshes that the look counted, each to a thousandth. */
static void
hold_minute(void)
{
	const uint32_t minute = 60000000u;
	const uint32_t due = (uint32_t)((uint64_t)minute * SMLM_HUB75_CLOCK_HZ /
	    ((uint64_t)SMLM_HUB75_TRANSFERS * SMLM_HUB75_PLANE_WORDS * 1000000u));
	uint32_t from, seen;

	pio1_hw->fdebug = QUEUE_FAULTS;
	from = ends;
	wait_us(minute);
	seen = ends - from;
	hold("refreshes in 60 s", seen,
	    seen >= due - due / 1000 && seen <= due + due / 1000);
	hold("the list stood still", stalled, !stalled);
	hold("the DMA met an error", smlm_hub75_block_failed(),
	    !smlm_hub75_block_failed());
	hold_queue();
}

/*
 * A thousand stops in the dark, first cycles after the start of list and each step
 * later than the one before.  Whether both channels rest is asked a while after.
 */
static void
hold_stops(const char *name, const smlm_hub75_list_t *list, uint32_t first,
    uint32_t step)
{
	const dma_channel_hw_t *const channels = &dma_hw->ch[SMLM_HUB75_CHANNEL];
	const uint32_t moves = DMA_CH0_CTRL_TRIG_EN_BITS |
	    DMA_CH0_CTRL_TRIG_BUSY_BITS;
	uint32_t most = 0;
	bool rests = true;

	for (uint32_t round = 0; round < 1000; round++) {
		uint32_t places[CHANNELS], readings;

		smlm_hub75_block_start(list);
		busy_wait_at_least_cycles(first + step * round);
		readings = smlm_hub75_block_stop();
		if (readings > most)
			most = readings;
		for (uint32_t i = 0; i < CHANNELS; i++)
			places[i] = channels[i].read_addr;
		busy_wait_at_least_cycles(500);
		for (uint32_t i = 0; i < CHANNELS; i++)
			rests = rests && places[i] == channels[i].read_addr &&
			    (channels[i].al1_ctrl & moves) == 0;
		smlm_rp2040_feed();
	}
	say(name, most);
	hold("  at rest after each", rests, rests);
}

/*
 * What a row in the latches shows while the pads are as a reset leaves them: with
 * apart columns from dot to dot, for two seconds, and then cleared.  The blocks of
 * first go into reset before the rest of the pads' two.
 */
#define	BANK	RESETS_RESET_IO_BANK0_BITS
#define	PADS	RESETS_RESET_PADS_BANK0_BITS
static void
show_dots(uint32_t apart, uint32_t first)
{
	const uint32_t both = BANK | PADS;

	smlm_panel_latch_row(apart);
	hw_set_bits(&resets_hw->reset, first);
	hw_set_bits(&resets_hw->reset, both);
	wait_us(2000000);
	hw_clear_bits(&resets_hw->reset, both);
	while ((~resets_hw->reset_done & both) != 0)
		;
	smlm_panel_hold_dark();
	smlm_panel_latch_row(SMLM_PANEL_NO_COLUMN);
	wait_us(1000000);
}

static void
run_case(void)
{
	static smlm_hub75_list_t link;
	bool against_down, against_up;

	read_released(&against_down, &against_up);
	smlm_hub75_block_start(&picture);
	look(true);

	smlm_rp2040_run_begin(SMLM_RP2040_BUILD);
	say("released, pulled down: level", against_down);
	say("released, pulled up: level", against_up);
	hold_minute();
	look(false);
	smlm_hub75_block_stop();
	smlm_panel_latch_row(SMLM_PANEL_NO_COLUMN);
	smlm_rp2040_run_out("dark");

	/* A plane takes 15840 cycles, of which the queue spares the first some 240. */
	hold_stops("most readings of a stop anywhere", &picture, 200, 37);
	hold_stops("most readings of a stop between planes", &picture, 15200, 1);
	/* What so many starts and stops have left of the queue, over some refreshes. */
	smlm_hub75_block_start(&picture);
	wait_us(1000);
	pio1_hw->fdebug = QUEUE_FAULTS;
	wait_us(50000);
	hold_queue();
	(void)smlm_hub75_block_stop();
	smlm_hub75_block_plane(&link, 0, words[0]);
	smlm_hub75_block_link(&link, &link);
	link.planes[0] = link.link;
	hold_stops("most readings of a stop in a link", &link, 200, 1);

	smlm_rp2040_run_out("eight red dots in a row if the line is low in a reset");
	show_dots(COLUMNS / 8, BANK | PADS);
	smlm_rp2040_run_out("four red dots in a row if it is low once released");
	show_dots(COLUMNS / 4, BANK);
	smlm_rp2040_run_end(every_fact_holds ? SMLM_RUN_RESULT_PASSED :
	    SMLM_RUN_RESULT_FAILED, 0);
}

#elif defined(SMLM_RP2350_CASE_picture_hang)

static void
run_case(void)
{
	smlm_hub75_block_start(&picture);
	look(true);
	wait_us(5000000);
	__asm__ volatile ("cpsid i");
	for (;;)
		;
}

#else
#error "no SMLM_RP2350_CASE_ for this build"
#endif

void
smlm_rp2040_main(void)
{
	smlm_rp2040_console_init();
	draw();
	run_case();
}
