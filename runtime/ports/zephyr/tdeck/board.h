/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The LilyGO T-Deck: the pads that the firmware uses itself, the select of the radio among
 * them until a program has that part.
 */

#ifndef SMLM_ZEPHYR_TDECK_BOARD_H
#define	SMLM_ZEPHYR_TDECK_BOARD_H

enum {
	/*
	 * High switches on the supply of the board's parts: the keyboard, the radio, the
	 * card, the trackball, the sound and the driver of the screen's light.
	 */
	SMLM_TDECK_SUPPLY = 10,
	/* The selects of the three parts on the SPI bus, low while one is spoken to. */
	SMLM_TDECK_RADIO_SELECT = 9,
	SMLM_TDECK_SCREEN_SELECT = 12,
	SMLM_TDECK_CARD_SELECT = 39,
	/* Low has the screen dark. */
	SMLM_TDECK_BACKLIGHT = 42,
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

#endif /* !SMLM_ZEPHYR_TDECK_BOARD_H */
