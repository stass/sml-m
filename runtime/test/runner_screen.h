/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip of a screen of 128 by 64 dots, as far as the runners' part on an I2C bus
 * plays it (runner_sensor.h): an SSD1306 by its maker's sheet, revision 1.1, whose
 * tables of commands say what each does and which values each takes.  Nothing here was
 * read from a real one.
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
 *
 * Two first bytes that the chip does not have are the test's: RUNNER_GLASS, with a
 * page and a column behind it, is answered with what a person sees from there on, eight
 * dots in a byte, the upper one lowest; and RUNNER_POWER_CUT takes the power away and
 * gives it back.
 */

#ifndef SMLM_RUNNER_SCREEN_H
#define SMLM_RUNNER_SCREEN_H

#include <stdint.h>

enum { RUNNER_GLASS = 0xf1, RUNNER_POWER_CUT = 0xf2 };

/* There are so many screens, and each function is told which one it is about. */
enum { RUNNER_SCREENS = 2 };

void	runner_screen_power_on(uint32_t which);

/*
 * One whole exchange: the bytes sent, and the wanted bytes of the reply, which may go
 * where those were.
 */
void	runner_screen_exchange(uint32_t which, const uint8_t *sent,
	    uint32_t count, uint8_t *reply, uint32_t wanted);

#endif /* !SMLM_RUNNER_SCREEN_H */
