/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The lines of the Interstate 75 W's socket for a HUB75 panel of 64 by 32 LEDs, and
 * a row that the processor sends by itself: startup clears the panel's latches so,
 * from flash and before the watchdog rule's decision, after which the panel lights
 * nothing whatever becomes of the line that enables its LEDs.
 */

#ifndef SMLM_PANEL_LINES_H
#define	SMLM_PANEL_LINES_H

#include <stdbool.h>
#include <stdint.h>

#include "chip_registers.h"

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

	SMLM_PANEL_COLUMNS = 64,
};

/*
 * The handler of the panel's DMA, the board's; a stray interrupt, which forces the reset,
 * in a firmware that has none.
 */
void	smlm_rp2350_panel(void);

/*
 * The board's too: whether the watchdog is fed at now, which every feed asks from thread
 * mode.  Always true in a firmware that has no panel for programs.
 */
bool	smlm_rp2350_panel_feeds(uint64_t now);

/* How long a level of a line stands: 100 ns at 150 MHz, the fastest clock. */
#define	SMLM_PANEL_SETTLE_CYCLES	16u

/*
 * Holds the LEDs off by the processor's own output, whatever the pad was: the level
 * is there before the pad is connected.
 */
[[gnu::always_inline]] static inline void
smlm_panel_hold_dark(void)
{
	smlm_chip_set_pad(SMLM_PANEL_DARK, true);
	smlm_chip_drive_pad(SMLM_PANEL_DARK);
	smlm_chip_connect_pad(SMLM_PANEL_DARK,
	    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0);
}

[[gnu::always_inline]] static inline void
smlm_panel_level(uint32_t pad, bool high)
{
	smlm_chip_set_pad(pad, high);
	busy_wait_at_least_cycles(SMLM_PANEL_SETTLE_CYCLES);
}

/* The distance of the red columns of a row that has none: past the last column. */
#define	SMLM_PANEL_NO_COLUMN	(SMLM_PANEL_COLUMNS + 1u)

/*
 * Latches a row in both halves, dark but for the upper half's red line in every
 * apart-th column.  The LEDs are held off, and the lines are given back at rest.
 */
[[gnu::always_inline]] static inline void
smlm_panel_latch_row(uint32_t apart)
{
	for (uint32_t pad = 0; pad < SMLM_PANEL_DARK; pad++) {
		smlm_chip_set_pad(pad, false);
		smlm_chip_drive_pad(pad);
		smlm_chip_connect_pad(pad,
		    IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0);
	}
	for (uint32_t column = 1; column <= SMLM_PANEL_COLUMNS; column++) {
		smlm_panel_level(SMLM_PANEL_RED, column % apart == 0);
		smlm_panel_level(SMLM_PANEL_CLOCK, true);
		smlm_panel_level(SMLM_PANEL_CLOCK, false);
	}
	smlm_panel_level(SMLM_PANEL_LATCH, true);
	smlm_panel_level(SMLM_PANEL_LATCH, false);
	for (uint32_t pad = 0; pad < SMLM_PANEL_DARK; pad++)
		smlm_chip_leave_pad(pad);
}

#endif /* !SMLM_PANEL_LINES_H */
