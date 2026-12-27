/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The stand-in's DMA that follows links (hub75_stand_in.h), over the list of
 * hub75_linked/hub75_list.h.  It reads a link before it needs it, and names the
 * transfer that ended a list.  The board holds the line of the released pad high.
 */

#include <string.h>

#include "hub75_stand_in.h"
#include "pin.h"

enum {
	BYTES = SMLM_HUB75_PLANE_WORDS * sizeof(uint16_t),
	LAST = SMLM_HUB75_TRANSFERS - 1,
	ENDS_LIST = 1 << 16,		/* in a transfer's control, over its bytes */
	LINKED = 1 + SMLM_HUB75_STAND_IN_AHEAD,
};

const bool smlm_hub75_dma_errors_interrupt = true;
const bool smlm_hub75_dma_reports_merge = false;

/* The transfer that is sent and those whose links were read; the last that ended. */
static const smlm_hub75_transfer_t *fetched[LINKED];
static const smlm_hub75_transfer_t *ended;

void
smlm_hub75_block_plane(smlm_hub75_list_t *list, uint32_t place,
    const uint16_t *words)
{
	smlm_hub75_transfer_t *const transfer = &list->transfers[place];

	transfer->control = BYTES | (place == LAST ? ENDS_LIST : 0);
	transfer->words = words;
	atomic_store(&transfer->next,
	    &list->transfers[(place + 1) % SMLM_HUB75_TRANSFERS]);
}

void
smlm_hub75_block_link(smlm_hub75_list_t *list, const smlm_hub75_list_t *next)
{
	atomic_store(&list->transfers[LAST].next, next->transfers);
}

void
smlm_hub75_dma_rest_line(void)
{
	smlm_pin_release(SMLM_HUB75_STAND_IN_PAD);
}

bool
smlm_hub75_dma_line_is_high(void)
{
	return (!smlm_posix_pin_driven(SMLM_HUB75_STAND_IN_PAD));
}

/* Reads the link of the transfer at place, for the next one. */
static void
fetch_after(uint32_t place)
{
	fetched[place + 1] = atomic_load(&fetched[place]->next);
}

void
smlm_hub75_dma_start(const smlm_hub75_list_t *list)
{
	fetched[0] = list->transfers;
	for (uint32_t i = 0; i < smlm_hub75_stand_in.ahead; i++)
		fetch_after(i);
}

const uint16_t *
smlm_hub75_dma_words(void)
{
	return (fetched[0]->words);
}

/* The next transfer's link was read before or is read now. */
bool
smlm_hub75_dma_advance(void)
{
	const smlm_hub75_transfer_t *const sent = fetched[0];
	const uint32_t ahead = smlm_hub75_stand_in.ahead;

	if ((sent->control & (ENDS_LIST - 1)) != BYTES)
		smlm_hub75_stand_in.refused++;
	if (ahead == 0)
		fetch_after(0);
	memmove(&fetched[0], &fetched[1], sizeof(fetched) - sizeof(fetched[0]));
	if (ahead != 0)
		fetch_after(ahead - 1);
	if ((sent->control & ENDS_LIST) == 0)
		return (false);
	ended = sent;
	return (true);
}

bool
smlm_hub75_dma_is_in(const smlm_hub75_list_t *list)
{
	return (ended == &list->transfers[LAST]);
}

bool
smlm_hub75_dma_visit(bool (*visit)(const uint16_t *words, const void *context),
    const void *context)
{
	for (uint32_t i = 0; i <= smlm_hub75_stand_in.ahead; i++) {
		const smlm_hub75_transfer_t *at = fetched[i];

		/* Two lists, so no way is longer than both. */
		for (uint32_t n = 0; n <= 2 * SMLM_HUB75_TRANSFERS; n++) {
			if (visit(at->words, context))
				return (true);
			at = atomic_load(&at->next);
		}
	}
	return (false);
}
