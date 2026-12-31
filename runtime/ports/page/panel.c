/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A HUB75 panel: panel.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_ROW_SHIFTED lights the pair of rows below the one that
 * the address names, and SMLM_PAGE_SEED_RED_FOR_BLUE has the lines of red and of blue
 * in each other's place.
 */

#include "panel.h"

enum {
	LINES = 6,		/* of color, three of each half */
	ALL_LINES = (1 << LINES) - 1,
	ADDRESSES = SMLM_HUB75_PAIRS - 1,
};

typedef struct {
	uint8_t		shifted[SMLM_HUB75_COLUMNS];	/* the lines of each column */
	uint32_t	next;		/* where the oldest is, which the next one replaces */
	uint8_t		latched[SMLM_HUB75_COLUMNS];
	uint32_t	pair;		/* that the address names */
	uint32_t	lit;		/* clocks of it that have no light yet */
	uint32_t	clocks[SMLM_HUB75_PAIRS];	/* that each pair is lit */
	uint32_t	light[SMLM_HUB75_PIXELS][SMLM_PAGE_COLOR_BYTES];	/* the clocks of each line */
} panel_t;

/* Gives the pair of rows the light of the clocks that it was lit. */
static void
give_light(panel_t *panel)
{
	uint32_t row, line;

	for (uint32_t i = 0; panel->lit != 0 && i < SMLM_HUB75_COLUMNS * LINES; i++) {
		line = i % LINES;
		row = panel->pair + (line < SMLM_HUB75_LOWER_SHIFT ? 0 : SMLM_HUB75_PAIRS);
		if ((panel->latched[i / LINES] >> line & 1) != 0)
			panel->light[row * SMLM_HUB75_COLUMNS + i / LINES]
			    [line % SMLM_HUB75_LOWER_SHIFT] += panel->lit;
	}
	panel->clocks[panel->pair] += panel->lit;
	panel->lit = 0;
}

static void
latch(panel_t *panel)
{
	for (uint32_t i = 0; i < SMLM_HUB75_COLUMNS; i++)
		panel->latched[i] =
		    panel->shifted[(panel->next + i) % SMLM_HUB75_COLUMNS];
}

/* A clock of the panel, with a word on its lines. */
static void
take(panel_t *panel, uint32_t word)
{
	uint32_t pair = word >> SMLM_HUB75_ADDRESS_SHIFT & ADDRESSES;

#ifdef SMLM_PAGE_SEED_ROW_SHIFTED
	pair = (pair + 1) & ADDRESSES;
#endif
	panel->shifted[panel->next] = word & ALL_LINES;
	panel->next = (panel->next + 1) % SMLM_HUB75_COLUMNS;
	if (pair != panel->pair || (word & SMLM_HUB75_LATCH) != 0)
		give_light(panel);
	panel->pair = pair;
	if ((word & SMLM_HUB75_LATCH) != 0)
		latch(panel);
	if ((word & SMLM_HUB75_DARK) == 0)
		panel->lit++;
}

static void
take_plane(panel_t *panel, const uint16_t words[SMLM_HUB75_PLANE_WORDS])
{
	for (uint32_t i = 0; i < SMLM_HUB75_PLANE_WORDS; i++)
		take(panel, words[i]);
}

/* The place of the color among the three of an LED. */
static uint32_t
place_of(char letter)
{
	return (letter == 'r' ? 0 : letter == 'g' ? 1 : 2);
}

void
smlm_page_panel_light(const smlm_hub75_list_t *list, const char *letters,
    uint8_t colors[SMLM_PAGE_PANEL_BYTES])
{
	panel_t panel = { .next = 0 };
	uint32_t place, clocks;

#ifdef SMLM_PAGE_SEED_RED_FOR_BLUE
	letters = "bgr";
#endif
	/* The first pair is lit by what the refresh before this one latched last. */
	take_plane(&panel, list->planes[SMLM_HUB75_TRANSFERS - 1]);
	__builtin_memset(panel.clocks, 0, sizeof(panel.clocks));
	__builtin_memset(panel.light, 0, sizeof(panel.light));
	for (uint32_t i = 0; i < SMLM_HUB75_TRANSFERS; i++)
		take_plane(&panel, list->planes[i]);
	give_light(&panel);
	for (uint32_t i = 0; i < SMLM_PAGE_PANEL_BYTES; i++) {
		place = i / SMLM_PAGE_COLOR_BYTES;
		clocks = panel.clocks[place / SMLM_HUB75_COLUMNS % SMLM_HUB75_PAIRS];
		colors[place * SMLM_PAGE_COLOR_BYTES + place_of(
		    letters[i % SMLM_PAGE_COLOR_BYTES])] = (uint8_t)(clocks == 0 ? 0 :
		    panel.light[place][i % SMLM_PAGE_COLOR_BYTES] * UINT8_MAX / clocks);
	}
}
