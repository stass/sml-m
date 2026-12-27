/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The stand-in's DMA of two channels (hub75_stand_in.h), over the list that the RP2350's
 * port has: one sends a plane, and the other reads the next transfer for it, of which
 * the last of a list is its link.  It has read nothing past what it sends, and a report
 * names no list: where the reading channel is when it is asked is all there is.  An
 * end meets that channel at each word of the next transfer in turn, before the first
 * among them.  The chip itself holds the line high.
 */

#include "hub75_stand_in.h"
#include "pin.h"

enum {
	WORDS = SMLM_HUB75_PLANE_WORDS / 2,
	PARTS = 4,			/* the words of a transfer */
	PART = sizeof(smlm_hub75_transfer_t) / PARTS,
};

const bool smlm_hub75_dma_errors_interrupt = false;
const bool smlm_hub75_dma_reports_merge = true;

/* What the sending channel sends, and the place that the reading one reads next. */
static const smlm_hub75_transfer_t *sending;
static const smlm_hub75_transfer_t *reading;
static uint32_t part;		/* of the transfer there, that it has read */
static uint32_t parts;		/* at the next end */

/* Stands for the address of the reading channel's place. */
static char place_register;

void
smlm_hub75_block_plane(smlm_hub75_list_t *list, uint32_t place,
    const uint16_t *words)
{
	list->planes[place] = (smlm_hub75_transfer_t){ .from = words,
	    .count = WORDS };
	list->link = (smlm_hub75_transfer_t){ .from = &list->next,
	    .to = &place_register, .count = 1 };
	atomic_store(&list->next, list->planes);
}

void
smlm_hub75_block_link(smlm_hub75_list_t *list, const smlm_hub75_list_t *next)
{
	atomic_store(&list->next, next->planes);
}

void
smlm_hub75_dma_rest_line(void)
{
	smlm_pin_drive(SMLM_HUB75_STAND_IN_PAD, true);
}

bool
smlm_hub75_dma_line_is_high(void)
{
	return (smlm_posix_pin_driven(SMLM_HUB75_STAND_IN_PAD) &&
	    smlm_posix_pin_high(SMLM_HUB75_STAND_IN_PAD));
}

/* Hands the transfer at its place over, whose first words it may have read. */
static void
read_transfer(void)
{
	sending = reading++;
	part = 0;
}

void
smlm_hub75_dma_start(const smlm_hub75_list_t *list)
{
	reading = list->planes;
	read_transfer();
	parts = smlm_hub75_stand_in.ahead;
}

const uint16_t *
smlm_hub75_dma_words(void)
{
	if (sending == NULL)
		read_transfer();
	if (sending->to != NULL || sending->count != WORDS)
		smlm_hub75_stand_in.refused++;
	return ((const uint16_t *)sending->from);
}

/* The transfer that its place leads to, a list's first one past a link. */
static const smlm_hub75_transfer_t *
after_link(const smlm_hub75_transfer_t *link)
{
	return (atomic_load(
	    (const _Atomic(const smlm_hub75_transfer_t *) *)link->from));
}

bool
smlm_hub75_dma_advance(void)
{
	if (reading->to != &place_register) {
		read_transfer();
		return (false);
	}
	reading = after_link(reading);
	sending = NULL;
	part = parts;
	parts = (parts + 1) % PARTS;
	return (true);
}

bool
smlm_hub75_dma_is_in(const smlm_hub75_list_t *list)
{
	const char *const place = (const char *)reading + part * PART;

	return (place > (const char *)list->planes &&
	    place <= (const char *)&list->link);
}

bool
smlm_hub75_dma_visit(bool (*visit)(const uint16_t *words, const void *context),
    const void *context)
{
	const smlm_hub75_transfer_t *at = reading;

	if (sending != NULL && visit((const uint16_t *)sending->from, context))
		return (true);
	/* Two lists, so no way is longer than both with their links. */
	for (uint32_t n = 0; n <= 2 * (SMLM_HUB75_TRANSFERS + 1); n++) {
		if (at->to == &place_register) {
			at = after_link(at);
			continue;
		}
		if (visit((const uint16_t *)at->from, context))
			return (true);
		at++;
	}
	return (false);
}
