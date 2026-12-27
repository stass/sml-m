/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A stand-in on a host for the block that sends a HUB75 panel's frames, for its DMA
 * and for the panel (hub75.h).  The DMA follows the links as they stand in memory
 * when it reads them, which is before it needs them, and reports an end late.  The
 * panel shifts, latches and lights as its lines say, and the light of each LED is
 * added up over a refresh.
 */

#ifndef SMLM_HUB75_STAND_IN_H
#define	SMLM_HUB75_STAND_IN_H

#include <stdbool.h>
#include <stdint.h>

#include "hub75.h"

/* The most links that the DMA reads ahead. */
#define	SMLM_HUB75_STAND_IN_AHEAD	3

/* The light of a color's least step in a refresh, in clocks. */
#define	SMLM_HUB75_STAND_IN_STEP	15

/* The clocks of light that each LED had in a refresh: red, green and blue. */
typedef struct smlm_hub75_light {
	uint32_t	clocks[SMLM_HUB75_PIXELS][3];
} smlm_hub75_light_t;

typedef struct smlm_hub75_stand_in {
	/* The test's: how far the DMA reads ahead and how late it reports. */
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
	bool				 released;	/* the pads */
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

/* Whether the DMA reads frame or can still come to it by the links as they are. */
bool	smlm_hub75_stand_in_reaches(const smlm_hub75_frame_t *frame);

#endif /* !SMLM_HUB75_STAND_IN_H */
