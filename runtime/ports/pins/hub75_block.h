/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A HUB75 panel of 64 by 32 LEDs and a chip's block that sends its frames, by a list of
 * DMA transfers that leads to its own beginning: what the driver of the panel (hub75.h)
 * asks of every such block.  The port's header hub75_list.h has the form of a list, and
 * its source the functions.
 */

#ifndef SMLM_HUB75_BLOCK_H
#define	SMLM_HUB75_BLOCK_H

#include <stdbool.h>
#include <stdint.h>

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
	SMLM_HUB75_PLANE_WORDS = SMLM_HUB75_PAIRS * SMLM_HUB75_CLOCKS,
	SMLM_HUB75_PLANES = 8,
	SMLM_HUB75_ONCE = 3,
	SMLM_HUB75_TRANSFERS = SMLM_HUB75_ONCE +
	    2 * ((1 << (SMLM_HUB75_PLANES - SMLM_HUB75_ONCE)) - 1),
};

/*
 * The panel's lines in a word, a halfword for each clock.  The colors are the socket's
 * names for the lines, whatever a panel lights by them.  hub75_list.h has the bits
 * SMLM_HUB75_LATCH and SMLM_HUB75_DARK, which keeps the LEDs off while it is high.  A
 * panel with a fifth address line has it low.
 */
enum {
	SMLM_HUB75_RED = 1 << 0,	/* of the upper half */
	SMLM_HUB75_GREEN = 1 << 1,
	SMLM_HUB75_BLUE = 1 << 2,
	SMLM_HUB75_LOWER_SHIFT = 3,	/* from a color's bit to the lower half's */
	SMLM_HUB75_ADDRESS_SHIFT = 6,	/* the lowest of the address's four bits */
};

/*
 * The port's form of a list, the type smlm_hub75_list_t: a transfer for each of its
 * SMLM_HUB75_TRANSFERS places, of the words of one plane, and what follows its end.
 */
#include "hub75_list.h"

/* What is known of where the DMA is, when a list has ended. */
typedef enum smlm_hub75_end {
	SMLM_HUB75_NO_END,		/* none ended */
	SMLM_HUB75_END,			/* in which list is not known */
	SMLM_HUB75_END_IN,		/* in the list asked for, or past its end */
} smlm_hub75_end_t;

/*
 * The block, its DMA and the pads.  None of these waits for the panel or for an
 * interrupt.  The handler and the engine's thread both call them, and the handler
 * interrupts the thread, on its core.
 *
 * smlm_hub75_block_plane has the list send words at place.  smlm_hub75_block_link has
 * next follow the end of list, by one store, which the DMA may read at any time.
 *
 * smlm_hub75_block_start takes the pads and sends from list on, along the links, where
 * nothing is sent, with no end interrupting.  The line that turns the LEDs off is high whatever the words say,
 * until smlm_hub75_block_light gives it to them, which is called while they are sent.
 * An error interrupts only once the start is complete, so that the handler's stop is
 * not undone.
 *
 * smlm_hub75_block_dark raises that line, whatever the words say, in any state.
 *
 * smlm_hub75_block_stop stops the block and its DMA, in any state but with no end
 * interrupting, and leaves the pads
 * so that this line is high.  At its return the DMA reads no memory any more, and no
 * end and no error of before is reported.  It returns how often it asked the DMA whether
 * it rests, for a port's test; the port states a bound, past which it forces the reset.
 *
 * smlm_hub75_block_report has an end of a list interrupt from now on, with one that
 * was not taken yet, or has none do so.
 *
 * smlm_hub75_block_ended takes the report that a list has ended since the last call,
 * and says whether the DMA is known to be in list, from then on or since: where that
 * leads to itself, the DMA comes to no other any more.  After an error it takes none.
 *
 * smlm_hub75_block_failed says whether the DMA has met an error and halted, until a stop
 * or a start.
 */
void		smlm_hub75_block_plane(smlm_hub75_list_t *list, uint32_t place,
		    const uint16_t *words);
void		smlm_hub75_block_link(smlm_hub75_list_t *list,
		    const smlm_hub75_list_t *next);
void		smlm_hub75_block_start(const smlm_hub75_list_t *list);
void		smlm_hub75_block_light(void);
void		smlm_hub75_block_dark(void);
uint32_t	smlm_hub75_block_stop(void);
void		smlm_hub75_block_report(bool interrupts);
smlm_hub75_end_t smlm_hub75_block_ended(const smlm_hub75_list_t *list);
bool		smlm_hub75_block_failed(void);

#endif /* !SMLM_HUB75_BLOCK_H */
