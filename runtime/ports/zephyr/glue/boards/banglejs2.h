/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The Bangle.js 2's own code beside Zephyr's.  The watch's one way back is its
 * maker's loader, which every reset passes and which the button opens there; and the
 * loader starts the chip's watchdog before it starts a firmware.  So a firmware that
 * stops, or whose button is held, has to end in the watchdog's reset.
 */

#ifndef SMLM_ZEPHYR_BANGLEJS2_H
#define	SMLM_ZEPHYR_BANGLEJS2_H

/* The pads of port 0 that the firmware sets itself. */
enum {
	SMLM_BANGLEJS2_SCREEN = 7,	/* high switches it on */
	SMLM_BANGLEJS2_BACKLIGHT = 8,	/* high lights it */
	SMLM_BANGLEJS2_BUTTON = 17,	/* low while pressed */
	SMLM_BANGLEJS2_MOTOR = 19,	/* high runs it */
};

/* The watchdog's period, as the maker's loader sets it. */
enum { SMLM_BANGLEJS2_WATCHDOG_MS = 5000 };

/*
 * The first code of every start, by the name under which Zephyr calls it before it
 * has touched memory.  It returns with flash closed until the next reset, under the
 * loader's watchdog, with interrupts masked; or it resets the chip.
 */
void	soc_early_reset_hook(void);

/*
 * The one feeder of the watchdog: feeds it unless the button is held or its pad is
 * anything but the input that shows that.  To be called from the firmware's loop
 * alone, so that a loop that stops is a reset.
 */
void	smlm_banglejs2_feed(void);

/*
 * Starts the slow clock, which the watchdog and the kernel count, by the name under
 * which Zephyr's driver calls it.  A clock that runs already goes on, and the source is
 * not written.  Waits for nothing.
 */
void	nrfx_clock_lfclk_start(void);

#endif /* !SMLM_ZEPHYR_BANGLEJS2_H */
