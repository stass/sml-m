/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip of a screen of 128 by 64 dots on an I2C bus: an SSD1306 by its maker's sheet,
 * revision 1.1, whose tables of commands say what each does and which values each takes.
 * Nothing here was read from a real one.
 *
 *	- The first byte of an exchange is 0x00 before commands and 0x40 before bytes of
 *	  the picture.  A command and its values may come in several exchanges.
 *	- A reply is the chip's status, whose bit 0x40 says that the screen is not lit.
 *	- Whoever sends a byte that is no command of the tables finds the screen dark
 *	  until its next start with power, since the sheet says of such a byte that
 *	  anything may follow; and whoever gives a command a value that its table does not
 *	  have, until the same command comes with one that it has.
 *	- Power on finds the picture's memory full of what it happened to hold, every
 *	  setting at the sheet's reset value, and the screen not lit.
 */

#ifndef SMLM_SSD1306_H
#define	SMLM_SSD1306_H

#include <stdbool.h>
#include <stdint.h>

enum {
	SMLM_SSD1306_COLUMNS = 128,
	SMLM_SSD1306_PAGES = 8,		/* each of eight rows of dots */
	SMLM_SSD1306_ROWS = 8 * SMLM_SSD1306_PAGES,
	SMLM_SSD1306_MOST_VALUES = 6,	/* behind a command */
};

/* The chip, which is one only from its power on.  Its members are ssd1306.c's alone. */
typedef struct smlm_ssd1306 {
	uint8_t		memory[SMLM_SSD1306_PAGES][SMLM_SSD1306_COLUMNS];
	uint8_t		command[1 + SMLM_SSD1306_MOST_VALUES];	/* not whole yet */
	uint32_t	command_bytes;
	bool		wrong;			/* a byte that no table has came */
	bool		open[UINT8_MAX + 1];	/* what a command sets, by a value that is in none */
	bool		lit;
	bool		pumped;			/* lit by the chip's own voltage */
	bool		scrolls;
	bool		inverse;
	bool		all_on;
	bool		columns_turned;
	bool		rows_turned;
	uint32_t	mode;
	uint32_t	column, first_column, last_column;
	uint32_t	page, first_page, last_page;
	uint32_t	last_row, offset, start_line;
	uint32_t	pins, pump, contrast;
} smlm_ssd1306_t;

void	smlm_ssd1306_power_on(smlm_ssd1306_t *chip);

/*
 * One whole exchange: the bytes sent, and the wanted bytes of the reply, which may go
 * where those were.
 */
void	smlm_ssd1306_exchange(smlm_ssd1306_t *chip, const uint8_t *sent,
	    uint32_t count, uint8_t *reply, uint32_t wanted);

/*
 * What a person sees of a column, from the left, in a page, from the top: eight dots in a
 * byte, the upper one lowest.
 */
uint8_t	smlm_ssd1306_glass(const smlm_ssd1306_t *chip, uint32_t page,
	    uint32_t column);

#endif /* !SMLM_SSD1306_H */
