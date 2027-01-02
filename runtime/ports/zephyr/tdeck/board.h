/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The LilyGO T-Deck: the pads of the trackball, of the screen, of the speaker and of the two
 * buses, which a program uses, and those that the firmware uses itself.
 */

#ifndef SMLM_ZEPHYR_TDECK_BOARD_H
#define	SMLM_ZEPHYR_TDECK_BOARD_H

#include <stdbool.h>
#include <stdint.h>

enum {
	/* The trackball's sensors, one for each direction. */
	SMLM_TDECK_BALL_UP = 3,
	SMLM_TDECK_BALL_DOWN = 15,
	SMLM_TDECK_BALL_LEFT = 1,
	SMLM_TDECK_BALL_RIGHT = 2,
	/*
	 * The ball's button, which joins the pad to ground.  The chip starts its loader
	 * and not its flash where it finds the pad low at a reset.
	 */
	SMLM_TDECK_BALL_PRESS = 0,
	/*
	 * High switches on the supply of the board's parts: the keyboard, the radio, the
	 * card, the trackball, the sound and the driver of the screen's light.
	 */
	SMLM_TDECK_SUPPLY = 10,
	/* The selects of the three parts on the SPI bus, low while one is spoken to. */
	SMLM_TDECK_RADIO_SELECT = 9,
	SMLM_TDECK_SCREEN_SELECT = 12,
	SMLM_TDECK_CARD_SELECT = 39,
	/* Low says that a byte to the screen is a command. */
	SMLM_TDECK_SCREEN_COMMAND = 11,
	/*
	 * Low has the screen dark, and a level that stays high has it lit at full.  The driver of
	 * the light takes a short low as one step of sixteen down.
	 */
	SMLM_TDECK_BACKLIGHT = 42,
	/* The I2C bus inside the board. */
	SMLM_TDECK_INTERNAL_DATA = 18,
	SMLM_TDECK_INTERNAL_CLOCK = 8,
	/* The chip's own USB port. */
	SMLM_TDECK_USB_MINUS = 19,
	SMLM_TDECK_USB_PLUS = 20,
	/* The chip has the pads 0 to 48. */
	SMLM_TDECK_PADS = 49,
	/*
	 * From the supply's switch to the first pad that is driven high toward a part
	 * behind it.  Chosen with room, and not measured.
	 */
	SMLM_TDECK_SETTLING_MS = 100,
};

/* No pad is a PWM channel's, and none lights an LED by itself. */
static inline bool
smlm_zephyr_has_channel(uint32_t pad)
{
	(void)pad;
	return (false);
}

static inline bool
smlm_zephyr_lit_low(uint32_t pad)
{
	(void)pad;
	return (false);
}

/*
 * The bus of the keyboard, and what an exchange there sends or brings back at most.  The
 * keyboard takes two bytes and gives five.  The controller could move 30; the room is
 * smaller for the keyboard's sake (board.c).
 */
enum {
	SMLM_ZEPHYR_I2C_BUSES = 1,
#ifndef SMLM_TDECK_SEED_ROOM
	SMLM_ZEPHYR_I2C_ROOM = 8,
#else
	/* Seeded fault: a room in which the keyboard could take a new firmware. */
	SMLM_ZEPHYR_I2C_ROOM = SMLM_TDECK_SEED_ROOM,
#endif
};

/*
 * The SPI bus inside the board, of the screen, the radio and the card, and the slowest and
 * the fastest clock there, in hertz, both of which are made.  The pads are reached through the
 * chip's matrix, which its maker states up to 40 MHz, and the board's maker clocks the
 * screen at that.
 */
enum {
	SMLM_ZEPHYR_SPI_CLOCK = 40,
	SMLM_ZEPHYR_SPI_OUT = 41,
	SMLM_ZEPHYR_SPI_IN = 38,
	SMLM_ZEPHYR_SPI_SLOWEST = 125000,
	SMLM_ZEPHYR_SPI_FASTEST = 40000000,
};

/*
 * The speaker: the clock of the bits, that of the words and the data of its amplifier, a
 * MAX98357A, which needs up to 7.5 ms of clocks before it plays, and a run is 8.
 *
 * The greatest level that the loudspeaker is given is a quarter of the full scale.  The
 * amplifier's gain is wired, and the loudspeaker's power is stated nowhere: at this level a
 * square wave, or a level that stands, is 1.8 V, 0.4 W at 8 ohms and 0.8 W at 4, and at
 * full scale it would be all that the supply has, at least four times as much.
 */
enum {
	SMLM_ZEPHYR_SPEAKER_CLOCK = 7,
	SMLM_ZEPHYR_SPEAKER_WORD = 5,
	SMLM_ZEPHYR_SPEAKER_DATA = 6,
	SMLM_ZEPHYR_SPEAKER_SILENT_RUNS = 1,
	SMLM_ZEPHYR_SPEAKER_REST = 0,
	SMLM_ZEPHYR_SPEAKER_MOST = 32768 / 4,
};

#endif /* !SMLM_ZEPHYR_TDECK_BOARD_H */
