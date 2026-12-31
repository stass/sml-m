/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A HUB75 panel of 64 by 32 color LEDs, from the words on its lines.  At each clock it
 * takes a bit for each color of a column, of the upper half and of the lower; a latch
 * hands a pair of rows to the LEDs, and they light the pair that the address names while
 * the line that turns them off is low.  What an eye sees of an LED is how long its colors
 * were lit in a refresh.  The panel has no clock and no state of its own.
 */

#ifndef SMLM_PAGE_PANEL_H
#define	SMLM_PAGE_PANEL_H

#include <stdint.h>

#include "hub75_block.h"
#include "smlm_page.h"
#include "strip.h"

enum { SMLM_PAGE_PANEL_BYTES = SMLM_HUB75_PIXELS * SMLM_PAGE_COLOR_BYTES };
static_assert(SMLM_HUB75_COLUMNS == SMLM_PAGE_PANEL_COLUMNS &&
    SMLM_HUB75_ROWS == SMLM_PAGE_PANEL_ROWS, "the panel that a page is told of");

/*
 * Writes the colors of the LEDs while the list is sent again and again: red, green and
 * blue of each, along the rows from the top left, each a share of 255 of the time that
 * its row is lit.  letters names the color that the panel lights by each of the socket's
 * three lines, red's first.
 */
void	smlm_page_panel_light(const smlm_hub75_list_t *list, const char *letters,
	    uint8_t colors[SMLM_PAGE_PANEL_BYTES]);

#endif /* !SMLM_PAGE_PANEL_H */
