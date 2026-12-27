/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A HUB75 panel of 64 by 32 LEDs as a strip of color LEDs: the generator of
 * color_led.h, for every chip with a block that puts a 16-bit word on its pads at
 * each clock, from memory, by a list of DMA transfers.  A pixel's place counts
 * along the rows, from the top left.
 *
 * The panel keeps no picture, so the list ends in its own beginning and the block
 * sends the frame again and again, with no work of the processor.  There are two
 * frames, the one that the block sends and the one that the program writes, which
 * change places at a show.
 *
 * A pair of rows that was lit when the list stops stays lit, at full current.  So
 * the line that turns the LEDs off is raised before each stop, and whoever runs the
 * engine asks smlm_hub75_look whether the list has stopped by itself.
 */

#ifndef SMLM_HUB75_H
#define	SMLM_HUB75_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "color_led.h"

/*
 * The panel sends a pair of rows at a time, one of each half, a bit of each color of
 * a pixel in each plane.  A row takes two clocks more than it has columns, in which
 * the address of the pair changes.  A refresh has the three lowest planes once, and
 * each higher one twice as often as the one below it.
 */
enum {
	SMLM_HUB75_COLUMNS = 64,
	SMLM_HUB75_ROWS = 32,
	SMLM_HUB75_PIXELS = SMLM_HUB75_COLUMNS * SMLM_HUB75_ROWS,
	SMLM_HUB75_PAIRS = SMLM_HUB75_ROWS / 2,
	SMLM_HUB75_CLOCKS = SMLM_HUB75_COLUMNS + 2,
	SMLM_HUB75_PLANES = 8,
	SMLM_HUB75_ONCE = 3,
	SMLM_HUB75_TRANSFERS = SMLM_HUB75_ONCE +
	    2 * ((1 << (SMLM_HUB75_PLANES - SMLM_HUB75_ONCE)) - 1),
};

/*
 * The panel's lines in a word, each a bit that the port leads to the line's pad.  The
 * colors are the socket's names for the lines, whatever a panel lights by them.  A
 * panel with a fifth address line has it low.  The LEDs are off while
 * SMLM_HUB75_DARK is high.
 */
enum {
	SMLM_HUB75_RED = 1 << 0,	/* of the upper half */
	SMLM_HUB75_GREEN = 1 << 1,
	SMLM_HUB75_BLUE = 1 << 2,
	SMLM_HUB75_LOWER_SHIFT = 3,	/* from a color's bit to the lower half's */
	SMLM_HUB75_ADDRESS_SHIFT = 6,	/* the lowest of the address's four bits */
	SMLM_HUB75_LATCH = 1 << 10,
	SMLM_HUB75_DARK = 1 << 11,
};

/*
 * A transfer of one plane, in the form that the DMA reads: three words on a core
 * of 32 bits, which a port asserts to be its block's.  The first is the port's.
 */
typedef struct smlm_hub75_transfer {
	uint32_t				 control;
	const uint16_t				*words;
	_Atomic(struct smlm_hub75_transfer *)	 next;
} smlm_hub75_transfer_t;

/* A frame, and the list that sends it, which names every plane. */
typedef struct smlm_hub75_frame {
	uint16_t		words[SMLM_HUB75_PLANES][SMLM_HUB75_PAIRS]
				    [SMLM_HUB75_CLOCKS];
	smlm_hub75_transfer_t	list[SMLM_HUB75_TRANSFERS];
} smlm_hub75_frame_t;

/*
 * The panel, in memory that the DMA reads.  The port's handler and the engine's
 * thread share the atomic words.
 */
typedef struct smlm_hub75 {
	smlm_hub75_frame_t		 frames[2];
	smlm_color_led_generator_t	*generator;	/* the last show's */
	bool				 built;
	_Atomic(uint32_t)		 drawn;		/* the program's frame */
	_Atomic(uint32_t)		 running;	/* 1 from a start on */
	/* 1 if the next look is to pass: from a start and from each end on. */
	_Atomic(uint32_t)		 alive;
} smlm_hub75_t;

struct smlm_color_led_port {
	smlm_hub75_t	*panel;
};

/*
 * The port's side: the block, its DMA and the pads.  None of these waits.  The
 * handler and the engine's thread both call them, and the handler interrupts the
 * thread, on its core, for the DMA's error and for an end of a list, to call
 * smlm_hub75_interrupted.
 *
 * smlm_hub75_block_control makes a transfer's first word, for one of bytes bytes, at
 * whose end the DMA reports where it is the last of a list.
 *
 * smlm_hub75_block_start takes the pads and sends from first on, along the links,
 * where nothing is sent.  The line that turns the LEDs off is high whatever the words
 * say, until smlm_hub75_block_light gives it to them, which is called while they are
 * sent.  An error interrupts only once the start is complete, so that the handler's
 * stop is not undone.
 *
 * smlm_hub75_block_dark raises that line, whatever the words say, in any state.
 *
 * smlm_hub75_block_stop stops the block and its DMA, in any state, and releases the
 * pads, where something on the board holds that line high.  At its return the DMA
 * reads no memory any more, and no end and no error of before it is reported.
 *
 * smlm_hub75_block_report has an end of a list interrupt from now on, with one that
 * was not taken yet, or has none do so.  An error in the list always interrupts.
 *
 * smlm_hub75_block_ended takes the DMA's report that a list has ended since the last
 * call, and returns the transfer that ended it, or null for no report.  It clears
 * the report before it reads which transfer that was, so that a later end is
 * reported again.
 *
 * smlm_hub75_block_failed takes the DMA's report that it met an error in the list and
 * halted, and says whether there was one.
 */
uint32_t	smlm_hub75_block_control(uint32_t bytes, bool last);
void		smlm_hub75_block_start(const smlm_hub75_transfer_t *first);
void		smlm_hub75_block_light(void);
void		smlm_hub75_block_dark(void);
void		smlm_hub75_block_stop(void);
void		smlm_hub75_block_report(bool interrupts);
const smlm_hub75_transfer_t *smlm_hub75_block_ended(void);
bool		smlm_hub75_block_failed(void);

/* The handler's part, for either interrupt of the DMA. */
void		smlm_hub75_interrupted(smlm_hub75_t *panel);

/*
 * Whether the panel's list is well: false if it ran through the whole time since the
 * last look and ended in none of it.  The time between two looks is longer than a
 * refresh, and the engine's thread asks.  A list that failed has left a pair of rows
 * lit, and smlm_hub75_dark is then due.
 */
bool		smlm_hub75_look(smlm_hub75_t *panel);

/*
 * Turns the panel dark for good: for a fatal error, in any state, with interrupts on
 * or off.
 */
void		smlm_hub75_dark(void);

/* The one end policy that a panel's entry admits. */
extern const uint8_t	smlm_hub75_ends[1];

/* Declares the panel name, a generator, for a board's table. */
#define	SMLM_HUB75_PANEL(name)						\
	enum { name##_pixels = SMLM_HUB75_PIXELS };			\
	static smlm_hub75_t name##_panel;				\
	static const smlm_color_led_port_t name##_port = {		\
		.panel = &name##_panel };				\
	static smlm_color_led_generator_t name = { .port = &name##_port }

/*
 * The entry of the panel by, whose unit in has every pad of the panel's socket and
 * whose line that turns the LEDs off is on pad.  It admits the panel's own length,
 * and every order without white, of which the lines' own is the usual one.
 */
#define	SMLM_HUB75_ENTRY(in, printed, pad, by)				\
	SMLM_COLOR_LED_ENTRY_OF(in, printed, pad, by,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_rgb,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_rbg,			\
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb,			\
	    SMLM_HUB75_PIXELS, smlm_hub75_ends, 1)

#endif /* !SMLM_HUB75_H */
