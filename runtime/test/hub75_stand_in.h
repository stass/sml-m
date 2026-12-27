/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A stand-in on a host for the block that sends a HUB75 panel's frames, for its DMA
 * and for the panel (hub75_block.h).  The DMA is one of two, each with the list of its
 * kind of chip: one that follows links (hub75_linked.c), and one of two channels
 * (hub75_channels.c).  It reads the links as they stand in memory, and reports an end
 * late.  The panel shifts, latches and lights as its lines say, and the light of each LED is
 * added up over a refresh.
 */

#ifndef SMLM_HUB75_STAND_IN_H
#define	SMLM_HUB75_STAND_IN_H

#include <stdbool.h>
#include <stdint.h>

#include "hub75.h"

/* The pad of the line that turns the LEDs off. */
#define	SMLM_HUB75_STAND_IN_PAD		14

/* The most that a test gives for how far the DMA has read ahead. */
#define	SMLM_HUB75_STAND_IN_AHEAD	3

/* The light of a color's least step in a refresh, in clocks. */
#define	SMLM_HUB75_STAND_IN_STEP	15

/* The clocks of light that each LED had in a refresh: red, green and blue. */
typedef struct smlm_hub75_light {
	uint32_t	clocks[SMLM_HUB75_PIXELS][3];
} smlm_hub75_light_t;

typedef struct smlm_hub75_stand_in {
	/*
	 * The test's: how far the DMA has read ahead at the end of a list, in links or
	 * in words of the next transfer, and how late it reports.
	 */
	uint32_t			 ahead;
	uint32_t			 late;		/* transfers */
	/* The color, from red on, that the panel lights by each of its color lines. */
	uint32_t			 wires[3];
	/*
	 * The panel whose handler the reports call, unless it is at work or a test
	 * keeps it from being called yet.
	 */
	smlm_hub75_t			*panel;
	bool				 handling;
	/*
	 * Called at the end of each refresh with its light, whole if the block had
	 * the line that turns the LEDs off all the while.
	 */
	void				(*refreshed)(const smlm_hub75_light_t *light,
					    bool whole);

	/* What is seen of the block. */
	bool				 running;
	bool				 lit;		/* the words have the line */
	uint32_t			 ends;		/* of lists */
	uint32_t			 lights;	/* the line given away */
	uint32_t			 interrupts;
	uint32_t			 rings;
	/*
	 * What must not be: a stop with the line low, light with no list, light
	 * around a change of rows, and light of rows of before the start.
	 */
	uint32_t			 refused;
} smlm_hub75_stand_in_t;

extern smlm_hub75_stand_in_t	smlm_hub75_stand_in;

/*
 * The state after a reset of the chip, with a pair of rows left in a panel whose lines
 * light their own colors.
 */
void	smlm_hub75_stand_in_reset(smlm_hub75_t *panel);

/* Sends count transfers, each followed by the interrupts that are due. */
void	smlm_hub75_stand_in_run(uint32_t count);

/* The list stands still from now on, by itself: with an error, or with none. */
void	smlm_hub75_stand_in_halt(bool error);

/* Whether nothing is sent and the panel's own line keeps the LEDs off. */
bool	smlm_hub75_stand_in_is_dark(void);

/* Whether the DMA reads frame or can still come to it by the links as they are. */
bool	smlm_hub75_stand_in_reaches(const smlm_hub75_frame_t *frame);

/*
 * What each DMA has of its own.  Its error interrupts always, or only with the reports of
 * ends; and it may be so late with a report that another end falls into it.
 */
extern const bool	smlm_hub75_dma_errors_interrupt;
extern const bool	smlm_hub75_dma_reports_merge;

/* Sets the line of the pad as a reset of the chip, or a stop, leaves it. */
void	smlm_hub75_dma_rest_line(void);
bool	smlm_hub75_dma_line_is_high(void);

/* Starts at list; has the words of the plane that is sent now. */
void	smlm_hub75_dma_start(const smlm_hub75_list_t *list);
const uint16_t *smlm_hub75_dma_words(void);

/* Goes on past the plane, and says whether its list has ended with it. */
bool	smlm_hub75_dma_advance(void);

/* Whether the DMA is known to be in list, at a report of an end. */
bool	smlm_hub75_dma_is_in(const smlm_hub75_list_t *list);

/*
 * Calls visit with the words of each plane that the DMA sends or can still come to by
 * the links as they are, until it answers true, and returns that.
 */
bool	smlm_hub75_dma_visit(bool (*visit)(const uint16_t *words, const void *context),
	    const void *context);

#endif /* !SMLM_HUB75_STAND_IN_H */
