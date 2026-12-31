/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The LEDs of a board that have no pin each but rows and columns of pins: the one of a row
 * and a column is lit while the row's pin is high and the column's low.  A program lights
 * one row after another, so often that an eye sees all at once.
 *
 * What an eye sees is told a round at a time.  A round ends where a row rises that has
 * risen in it before another one, so a picture whose rows all have their turns within a
 * round's longest time is told whole, and a row may be pulsed within its turn; and it
 * ends at the latest behind SMLM_PAGE_MATRIX_ROUND_US, since an eye sees apart what is further
 * apart than that.  An LED is as bright as its share of the round's time, up to an eighth of
 * it: in a round of five rows none is lit for more than a fifth, and a row's turn is
 * now and then a little shorter than another's.
 *
 * It has no clock of its own.  The times are in microseconds and never decrease.
 */

#ifndef SMLM_PAGE_MATRIX_H
#define	SMLM_PAGE_MATRIX_H

#include <stdint.h>

#include "smlm_page.h"

enum {
	SMLM_PAGE_MATRIX_ROUND_US = 50000,
	/* The part of a round's time from which on an LED is as bright as it gets. */
	SMLM_PAGE_MATRIX_FULL_PART = 8,
	SMLM_PAGE_MATRIX_LEDS = SMLM_PAGE_MATRIX_ROWS * SMLM_PAGE_MATRIX_COLUMNS,
	SMLM_PAGE_MATRIX_BYTES = 3 * SMLM_PAGE_MATRIX_LEDS,
};

/* The pins of the rows from the top, and of the columns from the left. */
typedef struct smlm_page_matrix_wires {
	uint8_t		rows[SMLM_PAGE_MATRIX_ROWS];
	uint8_t		columns[SMLM_PAGE_MATRIX_COLUMNS];
} smlm_page_matrix_wires_t;

/* Those of the drawn board's table, or null for a board without such LEDs. */
extern const smlm_page_matrix_wires_t	*const smlm_page_matrix;

/* LEDs of null bytes are dark, and their round began at time 0. */
typedef struct smlm_page_matrix {
	uint64_t	began;		/* the round */
	uint64_t	counted;	/* to here, in the round */
	uint32_t	high;		/* a bit for each row that is */
	uint32_t	low;		/* and for each column */
	uint32_t	risen;		/* a bit for each row that did in the round */
	uint32_t	last;		/* the row that rose last */
	uint32_t	lit[SMLM_PAGE_MATRIX_LEDS];	/* in the round, for how long */
	uint8_t		colors[SMLM_PAGE_MATRIX_BYTES];
} smlm_page_matrix_t;

/* Dark LEDs whose first round begins now. */
smlm_page_matrix_t	smlm_page_matrix_from(uint64_t now);

/* The pin, which may be none of these LEDs', has this level from now on. */
void	smlm_page_matrix_drive(smlm_page_matrix_t *matrix,
	    const smlm_page_matrix_wires_t *wires, uint32_t pin,
	    smlm_page_level_t level, uint64_t now);

/*
 * The colors of the LEDs by the last round that ended until now: three bytes for each, red,
 * green and blue, row after row from the top left.  They are red LEDs.
 */
const uint8_t	*smlm_page_matrix_colors(smlm_page_matrix_t *matrix, uint64_t now);

#endif /* !SMLM_PAGE_MATRIX_H */
