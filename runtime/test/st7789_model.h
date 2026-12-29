/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip of a color screen, an ST7789 as far as its maker's sheet says how one takes a
 * picture (ST7789VW, version 1.0, September 2017).  Nothing here was read from a real one.
 *
 *	- A byte that goes out while the line is low is a command, and one while it is
 *	  high a number of the last command.  A command ends the one before it, and its
 *	  numbers may come in several exchanges.
 *	- The chip's memory has 240 columns and 320 rows.  Three bits of its order say in
 *	  which it counts through them, and a dot goes to the place behind the last one.
 *	- A reset by command puts back every setting but the format of a dot and that
 *	  order, and leaves the screen asleep and dark, and its memory as it is.
 *	- Power on finds the memory full of what it happened to hold.
 *
 * What it does not play it shows as a dark screen.  A reset ends that for a command of the
 * sheet that changes how the memory is shown, a window outside the memory, a dot behind a
 * full window and one in another format than 16 bits; and only a power cut for what the
 * sheet leaves open: a command of no table, a number too many, and what a test calls
 * wrong.  The times that the sheet asks between two commands are the test's to look at.
 */

#ifndef SMLM_ST7789_MODEL_H
#define SMLM_ST7789_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { ST7789_COLUMNS = 240, ST7789_ROWS = 320, ST7789_NUMBERS = 6 };

typedef struct {
	uint32_t	first, last;
} st7789_span_t;

typedef struct {
	uint16_t		memory[ST7789_ROWS][ST7789_COLUMNS];
	uint8_t			command;	/* the last one */
	uint8_t			numbers[ST7789_NUMBERS];
	uint32_t		number_count;
	bool			wrong;		/* until a power cut, what the chip does */
	bool			unknown;	/* until a reset, what is seen */
	bool			asleep;
	bool			lit;
	bool			inverted;
	uint8_t			format;
	uint8_t			order;
	st7789_span_t		columns, rows;	/* in the chip's order */
	uint32_t		column, row;	/* of the next dot */
	bool			full;		/* the window has all its dots */
	uint8_t			upper_half;	/* of a dot whose lower half is to come */
	bool			half;
} st7789_t;

/* The power is there again. */
void		st7789_power_on(st7789_t *s);

/* A byte with the level of the data or command line under it. */
void		st7789_byte(st7789_t *s, bool line, uint8_t byte);

/* Whether the screen is lit, and a dot of the memory as it is then seen. */
bool		st7789_shows(const st7789_t *s);
uint32_t	st7789_seen(const st7789_t *s, uint32_t row, uint32_t column);

#endif /* !SMLM_ST7789_MODEL_H */
