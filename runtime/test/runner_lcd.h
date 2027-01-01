/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A display of four lines of 20 characters on the runners' I2C bus, which plays an
 * HD44780U (ADE-207-272, revision 0.0) behind a PCF8574 (SCPS068K) as far as their makers'
 * sheets say how they answer.  It is a part that a test made up, and nothing here was read
 * from a real one.
 *
 * Each byte sent sets the eight wires of the expander, and each byte of a reply says how
 * they are: RS, R/W, E, the light, and the four upper ones of data.  The display takes what
 * they say where E falls.  It is stuck, and shows nothing from then on, where RS or R/W
 * changes together with E, or a wire of data as E falls, since no sheet says what it reads
 * then; but for the first fall of E behind an exchange that was cut off with E high, where it
 * takes what the wires said before.  Its commands take no time here.  It gets its power with its memory full of question
 * marks, eight wires, one line, and nothing shown.
 *
 * Two bytes of which the first is RUNNER_LCD_GLASS, which leaves the light off, are the
 * test's: they are answered with what a person sees of the line that the second one says,
 * a code for each place from the left, or 0 where the display shows nothing,
 * has its light off or shows a cursor.
 */

#ifndef SMLM_RUNNER_LCD_H
#define SMLM_RUNNER_LCD_H

#include <stdint.h>

enum { RUNNER_LCD_ADDRESS = 0x27, RUNNER_LCD_GLASS = 0xf1 };

void	runner_lcd_power_on(void);

/*
 * One whole exchange: the bytes sent, and the wanted bytes of the reply, which may go
 * where those were.
 */
void	runner_lcd_exchange(const uint8_t *sent, uint32_t count, uint8_t *reply,
	    uint32_t wanted);

/* An exchange that failed: all of its bytes but the last have arrived. */
void	runner_lcd_exchange_cut(const uint8_t *sent, uint32_t count);

#endif /* !SMLM_RUNNER_LCD_H */
