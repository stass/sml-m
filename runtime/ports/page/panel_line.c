/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The socket of a HUB75 panel: panel_line.h. */

#include "page_time.h"
#include "panel.h"
#include "panel_line.h"
#include "smlmicro.h"

/* How long a refresh takes, in microseconds. */
enum {
	REFRESH_US = (uint64_t)SMLM_HUB75_TRANSFERS * SMLM_HUB75_PLANE_WORDS *
	    1000000 / SMLM_HUB75_CLOCK_HZ,
};

static struct {
	const smlm_hub75_list_t	*sent;		/* or null */
	uint64_t		 began;		/* the refresh that is sent: microseconds */
	bool			 ended;		/* a refresh, and nobody took the report */
	bool			 reports;	/* to the driver */
	bool			 lit;		/* the words have the line of the LEDs */
	bool			 is_told;	/* colors are those of what is sent */
	uint8_t			 colors[SMLM_PAGE_PANEL_BYTES];
} line;

/*
 * What the block has sent by now.  A list is followed at a refresh's end alone, and the
 * one that follows leads to itself, so the first end is the only one that changes any.
 */
static void
send_until(uint64_t now)
{
	const smlm_hub75_list_t *next;

	if (line.sent == NULL || now - line.began < REFRESH_US)
		return;
	line.began += (now - line.began) / REFRESH_US * REFRESH_US;
	line.ended = true;
	next = atomic_load(&line.sent->next);
	if (next != line.sent)
		line.is_told = false;
	line.sent = next;
}

void
smlm_hub75_block_plane(smlm_hub75_list_t *list, uint32_t place, const uint16_t *words)
{
	list->planes[place] = words;
}

/* The refreshes that ended before this went by the old link. */
void
smlm_hub75_block_link(smlm_hub75_list_t *list, const smlm_hub75_list_t *next)
{
	send_until(smlm_page_now());
	atomic_store(&list->next, next);
}

void
smlm_hub75_block_start(const smlm_hub75_list_t *list)
{
	line.sent = list;
	line.began = smlm_page_now();
	line.ended = false;
	line.lit = false;
}

void
smlm_hub75_block_light(void)
{
	line.lit = true;
	line.is_told = false;
}

void
smlm_hub75_block_dark(void)
{
	line.lit = false;
}

/* Nothing here reads the lists by itself, so it rests at once. */
uint32_t
smlm_hub75_block_stop(void)
{
	line.sent = NULL;
	line.ended = false;
	line.lit = false;
	return (0);
}

void
smlm_hub75_block_report(bool interrupts)
{
	line.reports = interrupts;
}

smlm_hub75_end_t
smlm_hub75_block_ended(const smlm_hub75_list_t *list)
{
	if (!line.ended)
		return (SMLM_HUB75_NO_END);
	line.ended = false;
	return (line.sent == list ? SMLM_HUB75_END_IN : SMLM_HUB75_END);
}

bool
smlm_hub75_block_failed(void)
{
	return (false);
}

uint64_t
smlm_page_panel_line_due(void)
{
	return (line.sent != NULL && line.reports ? line.began + REFRESH_US :
	    SMLM_NEVER);
}

void
smlm_page_panel_line_serve(uint64_t now)
{
	send_until(now);
	if (line.ended && line.reports)
		smlm_hub75_interrupted(smlm_page_panel);
}

void
smlm_page_panel_line_end(void)
{
	if (smlm_page_panel != NULL)
		smlm_hub75_quiesce(smlm_page_panel);
	__builtin_memset(&line, 0, sizeof(line));
}

/* The order of the panel's lines is the one that the project file states. */
static const char *
letters_of(const smlm_hub75_t *panel)
{
	const smlm_hub75_place_t *const place = atomic_load(&panel->sent);

	return (smlm_page_letters_of(place->generator->order));
}

const uint8_t *
smlm_page_panel_line_colors(uint64_t now)
{
	send_until(now);
	if (!line.lit) {
		__builtin_memset(line.colors, 0, sizeof(line.colors));
		line.is_told = false;
	} else if (!line.is_told) {
		smlm_page_panel_light(line.sent, letters_of(smlm_page_panel),
		    line.colors);
		line.is_told = true;
	}
	return (line.colors);
}
