/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The lines of the Interstate 75 W's socket for a HUB75 panel, for whoever drives them
 * and for the page that draws the board (ports/page).
 */

#ifndef SMLM_PANEL_SOCKET_H
#define	SMLM_PANEL_SOCKET_H

/*
 * Each line's pad.  The colors come first, red, green and blue as the socket names
 * them, of the upper half and of the lower.  The LEDs are off while DARK is high.
 */
enum {
	SMLM_PANEL_RED = 0,
	SMLM_PANEL_ADDRESS = 6,		/* the lowest of five, the fifth held low */
	SMLM_PANEL_CLOCK = 11,
	SMLM_PANEL_LATCH = 12,
	SMLM_PANEL_DARK = 13,
	SMLM_PANEL_LINES = 14,		/* from pad 0 on */
};

/* The panel's clocks in a second. */
#define	SMLM_HUB75_CLOCK_HZ	10000000u

/* The unit in of a board's table that has every pad of the socket. */
#define	SMLM_PANEL_SOCKET_UNIT(in)					\
	[in] = {							\
	    .pins = (const uint16_t[SMLM_PANEL_LINES]){ 0, 1, 2, 3, 4, 5, \
		6, 7, 8, 9, 10, 11, 12, 13 },				\
	    .pin_count = SMLM_PANEL_LINES },

#endif /* !SMLM_PANEL_SOCKET_H */
