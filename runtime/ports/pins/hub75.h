/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A HUB75 panel of 64 by 32 LEDs as a strip of color LEDs: the generator of
 * color_led.h, for every chip with a block that puts a 16-bit word on its pads at
 * each clock, from memory, by a list of DMA transfers.  A pixel's place counts
 * along the rows, from the top left.  The block is hub75_block.h's.
 *
 * The panel keeps no picture, so the list ends in its own beginning and the block
 * sends the frame again and again, with no work of the processor.  There are two
 * frames, the one that the block sends and the one that the program writes, which
 * change places at a show.  Both lie in the storage of the panel's place, so the
 * memory of an engine that is given up is free only behind smlm_hub75_quiesce.
 *
 * A pair of rows that was lit when the list stops stays lit, at full current.  So
 * the line that turns the LEDs off is raised before each stop, and whoever runs the
 * engine asks smlm_hub75_look whether the list has stopped by itself.
 */

#ifndef SMLM_HUB75_H
#define	SMLM_HUB75_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "color_led.h"
#include "hub75_block.h"

/* A frame, and the list that sends it, which names every plane. */
typedef struct smlm_hub75_frame {
	uint16_t		words[SMLM_HUB75_PLANES][SMLM_HUB75_PAIRS]
				    [SMLM_HUB75_CLOCKS];
	smlm_hub75_list_t	list;
} smlm_hub75_frame_t;

/*
 * The panel's place, in memory that the DMA reads and that comes cleared.  The port's
 * handler and the engine's thread share the atomic word.
 */
typedef struct smlm_hub75_place {
	smlm_color_led_generator_t	*generator;	/* the driver's */
	_Atomic(uint32_t)		 drawn;		/* the program's frame */
	bool				 built;		/* both frames */
	smlm_hub75_frame_t		 frames[2];
} smlm_hub75_place_t;
static_assert(offsetof(smlm_hub75_place_t, generator) == 0,
    "where the driver has it");

/*
 * What a firmware keeps of its panel, for the port's handler and the engine's thread.
 * sent is the place whose list the block was started on, until the end of its holder or
 * the port's quiesce stops it.  A list that an error or smlm_hub75_dark stopped keeps it
 * until then, for the looks to find that list stopped.
 */
typedef struct smlm_hub75 {
	_Atomic(smlm_hub75_place_t *)	 sent;
	/* 1 if the next look is to pass: from a start and from each end on. */
	_Atomic(uint32_t)		 alive;
} smlm_hub75_t;

/* The panel's part of its generator, and the functions that serve it. */
typedef struct smlm_hub75_port {
	smlm_hub75_t	*panel;
} smlm_hub75_port_t;

extern const smlm_color_led_functions_t	smlm_hub75_functions;

/* The part of the port's handler, for an end of a list and for an error of the DMA. */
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

/*
 * The part of the port's quiesce, once the engine is given up and its devices are reset,
 * with the panel's handler no longer called: stops the list, whose DMA reads no memory at
 * the return, and gives back the frame of a show whose proof does not come any more, with
 * a reset that waited for it carried out.  Nothing leads to the panel's place then.
 */
void		smlm_hub75_quiesce(smlm_hub75_t *panel);

/* The one end policy that a panel's entry admits. */
extern const uint8_t	smlm_hub75_ends[1];

/* Declares the panel name, a generator, for a board's table. */
#define	SMLM_HUB75_PANEL(name)						\
	enum { name##_pixels = SMLM_HUB75_PIXELS };			\
	static smlm_hub75_t name##_panel;				\
	static const smlm_hub75_port_t name##_port = {			\
		.panel = &name##_panel };				\
	static smlm_color_led_generator_t name = {			\
		.functions = &smlm_hub75_functions, .port = &name##_port }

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
	    SMLM_HUB75_PIXELS, smlm_hub75_ends, 1,			\
	    sizeof(smlm_hub75_place_t), 0, 0)

#endif /* !SMLM_HUB75_H */
