/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The link to one watch (watch_link.h). */

#include <string.h>

#include "watch_link.h"

enum {
	/* The person answers the system's question, or holds the watch's button. */
	SCAN_MS = 60000,
	/* Another watch is found by then: each says who it is several times a second. */
	ANOTHER_MS = 2000,
	/* A link, or after a reset the maker's loader, a start and a link. */
	LINK_MS = 20000,
};

static void
over(watch_link_t *l, watch_end_t end)
{
	if (l->stage == WATCH_OVER)
		return;
	l->stage = WATCH_OVER;
	l->radio->end(l->radio->context, end);
}

void
watch_link_begin(watch_link_t *l, const watch_radio_t *radio, int64_t now)
{
	*l = (watch_link_t){ .radio = radio, .stage = WATCH_STARTING,
	    .ends = now + SCAN_MS };
}

void
watch_link_radio(watch_link_t *l, watch_radio_state_t state, int64_t now)
{
	if (state == WATCH_RADIO_REFUSED) {
		over(l, WATCH_END_REFUSED);
	} else if (state == WATCH_RADIO_OFF) {
		over(l, WATCH_END_OFF);
	} else if (state == WATCH_RADIO_UNKNOWN) {
		/* What was found or linked before is void. */
		if (l->stage != WATCH_STARTING)
			over(l, WATCH_END_FAILED);
	} else if (l->stage == WATCH_STARTING) {
		l->stage = WATCH_SCANNING;
		l->ends = now + SCAN_MS;
		l->radio->scan(l->radio->context);
	}
}

void
watch_link_found(watch_link_t *l, void *peer, int64_t now)
{
	if (l->stage != WATCH_SCANNING || peer == l->peer)
		return;
#ifndef SMLM_WATCH_LINK_SEED_FIRST_FOUND
	/* Seeded fault: without this, any one of several watches is loaded. */
	if (l->peer != NULL) {
		over(l, WATCH_END_SEVERAL);
		return;
	}
#endif
	l->peer = peer;
	l->ends = now + ANOTHER_MS;
}

/* Writes what waits, unless a write is under way. */
static void
send(watch_link_t *l)
{
	if (l->stage != WATCH_LINKED || l->under_way != 0 || l->count == 0)
		return;
	l->under_way = l->count < l->room ? l->count : l->room;
	l->radio->write(l->radio->context, l->queue, l->under_way);
}

void
watch_link_ready(watch_link_t *l, size_t room)
{
	if (l->stage != WATCH_LINKING)
		return;
	l->stage = WATCH_LINKED;
	l->room = room;
#ifndef SMLM_WATCH_LINK_SEED_KEEPS_QUEUE
	/* Seeded fault: without this, a line goes on on another link. */
	l->under_way = l->count = 0;
#endif
}

void
watch_link_unserved(watch_link_t *l)
{
	over(l, WATCH_END_GONE);
}

void
watch_link_lost(watch_link_t *l, int64_t now)
{
	if (l->stage == WATCH_LINKED) {
		l->stage = WATCH_LINKING;
		l->ends = now + LINK_MS;
		l->under_way = 0;
	}
	l->parted = l->stage == WATCH_LINKING;
}

void
watch_link_said(watch_link_t *l, const uint8_t *bytes, size_t count)
{
	if (l->stage != WATCH_OVER && count > 0)
		l->radio->tell(l->radio->context, bytes, count);
}

void
watch_link_written(watch_link_t *l, bool taken)
{
	if (l->stage != WATCH_LINKED || l->under_way == 0)
		return;
	/* Behind a gap, the rest of a line says nothing. */
	if (!taken)
		l->under_way = l->count;
	l->count -= l->under_way;
	memmove(l->queue, l->queue + l->under_way, l->count);
	l->under_way = 0;
	send(l);
}

void
watch_link_input(watch_link_t *l, const uint8_t *bytes, size_t count)
{
	if (count == 0) {
		over(l, WATCH_END_CLOSED);
		return;
	}
	if (l->stage != WATCH_LINKED || l->room == 0 ||
	    count > WATCH_QUEUE - l->count)
		return;
	memcpy(l->queue + l->count, bytes, count);
	l->count += count;
	send(l);
}

void
watch_link_tick(watch_link_t *l, int64_t now)
{
	const bool ended = now >= l->ends;

	switch (l->stage) {
	case WATCH_STARTING:
		/* The system still asks the person whether it may. */
		if (ended)
			over(l, WATCH_END_REFUSED);
		break;
	case WATCH_SCANNING:
		if (ended && l->peer == NULL) {
			over(l, WATCH_END_NONE);
		} else if (ended) {
			l->stage = WATCH_LINKING;
			l->ends = now + LINK_MS;
			l->radio->connect(l->radio->context, l->peer);
		}
		break;
	case WATCH_LINKING:
		if (ended) {
			over(l, WATCH_END_GONE);
		} else if (l->parted) {
			l->parted = false;
			l->radio->connect(l->radio->context, l->peer);
		}
		break;
	case WATCH_LINKED:
	case WATCH_OVER:
		break;
	}
}
