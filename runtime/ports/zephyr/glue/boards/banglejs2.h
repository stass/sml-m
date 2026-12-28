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

#include <stdbool.h>

/*
 * The pads that the firmware sets itself, the button's of its port and the others of
 * port 0.  SMLM_BANGLEJS2_REHEARSAL has them on an nRF52840 Dongle, where the way back
 * is rehearsed: its button SW1, and for the loads contacts at the edge with nothing
 * attached, since a pad of the watch's loads is wired to the Dongle's reset there.
 *
 * SMLM_BANGLEJS2_ON_DONGLE has the watch's ready-made firmware there, with the watch's
 * own pads but for that one.  The button's is a contact at the edge with nothing attached.
 */
#ifdef SMLM_BANGLEJS2_REHEARSAL
#define	SMLM_BANGLEJS2_BUTTON_PORT	NRF_P1
enum {
	SMLM_BANGLEJS2_SCREEN = 13,
	SMLM_BANGLEJS2_BACKLIGHT = 15,
	SMLM_BANGLEJS2_BUTTON = 6,
	SMLM_BANGLEJS2_MOTOR = 17,
};
#else
#define	SMLM_BANGLEJS2_BUTTON_PORT	NRF_P0
enum {
	SMLM_BANGLEJS2_SCREEN = 7,	/* high switches it on */
	SMLM_BANGLEJS2_BACKLIGHT = 8,	/* high lights it */
	SMLM_BANGLEJS2_BUTTON = 17,	/* low while pressed */
#ifdef SMLM_BANGLEJS2_ON_DONGLE
	SMLM_BANGLEJS2_MOTOR = 22,
#else
	SMLM_BANGLEJS2_MOTOR = 19,	/* high runs it */
#endif
};
#endif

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
 * alone, so that a loop that stops is a reset.  Answers whether it fed, which is
 * whether the button is released, by the one reading that it goes by.
 */
bool	smlm_banglejs2_feed(void);

/*
 * Starts the slow clock, which the watchdog and the kernel count, by the name under
 * which Zephyr's driver calls it.  A clock that runs already goes on, and the source is
 * not written.  Waits for nothing.
 */
void	nrfx_clock_lfclk_start(void);

#endif /* !SMLM_ZEPHYR_BANGLEJS2_H */
