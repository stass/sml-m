/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The socket of a HUB75 panel: the block for the driver of such a panel
 * (ports/pins/hub75_block.h), with the panel on it.  It sends the driver's list again
 * and again on the board's clock, as long for a refresh as the chip's block does, and
 * goes over to the list that follows at a refresh's end.  Nothing interrupts: the board
 * looks for that end before each run.
 */

#ifndef SMLM_PAGE_PANEL_LINE_H
#define	SMLM_PAGE_PANEL_LINE_H

#include <stdint.h>

#include "hub75.h"

/* The panel of the drawn board's table, or null for a board without the socket. */
extern smlm_hub75_t	*const smlm_page_panel;

/* Declares the panel name, a drawn board's only one, for its table. */
#define	SMLM_PAGE_OWN_PANEL(name)					\
	SMLM_HUB75_PANEL(name);						\
	smlm_hub75_t *const smlm_page_panel = &name##_panel

/*
 * When the refresh ends whose end the driver waits for, in microseconds, or SMLM_NEVER
 * while it waits for none.
 */
uint64_t	smlm_page_panel_line_due(void);

/* Tells the driver of that end, if it has come by now. */
void		smlm_page_panel_line_serve(uint64_t now);

/*
 * The devices of the program were reset: brings the panel to rest, dark, whatever the
 * time, and with it all that leads into the program's memory.
 */
void		smlm_page_panel_line_end(void);

/* The colors that the panel shows at the time now: three bytes for each LED (panel.h). */
const uint8_t	*smlm_page_panel_line_colors(uint64_t now);

#endif /* !SMLM_PAGE_PANEL_LINE_H */
