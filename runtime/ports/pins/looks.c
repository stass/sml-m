/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The looks at pads that change: looks.h.
 *
 * The unit is in one of two states.  At rest every pad is asked for the level that it
 * did not have when it was read last, and the timer is off.  While looking no pad is
 * asked for anything, and the timer is set.  Whatever a wire does between two calls of
 * the port, it has the level that is asked for or the one that was read, so no change
 * that lasts is missed on the way from one state to the other.
 */

#include <stddef.h>

#include "looks.h"
#include "smlmicro.h"

static uint32_t
lock(smlm_looks_t *looks)
{
	return (looks->port->lock(looks));
}

static void
unlock(smlm_looks_t *looks, uint32_t before)
{
	looks->port->unlock(looks, before);
}

static uint32_t
levels_of(smlm_looks_t *looks, const smlm_looks_line_t *line)
{
	uint32_t levels = 0;

	for (uint32_t i = 0; i < line->pad_count; i++)
		if (looks->port->level(looks, line->pads[i]))
			levels |= 1u << i;
	return (levels);
}

/*
 * Asks for each pad of the line at the level that it was not read at.  A report that an
 * asking makes itself has begun the looks, and takes all of the asking back.
 */
static void
ask_line(smlm_looks_t *looks, const smlm_looks_line_t *line)
{
	for (uint32_t i = 0; i < line->pad_count && !looks->looking; i++)
		looks->port->ask(looks, line->pads[i],
		    (line->levels >> i & 1) == 0);
}

static void
forget_line(smlm_looks_t *looks, const smlm_looks_line_t *line)
{
	for (uint32_t i = 0; i < line->pad_count; i++)
		looks->port->forget(looks, line->pads[i]);
}

/* Tells the line of the rest that its pads have had, if it has not been told. */
static void
tell_rest(smlm_looks_line_t *line, uint64_t now)
{
	if (line->rested || now - line->changed_at < line->rest)
		return;
	line->rested = true;
	line->told->rested(line);
}

/* Tells the line of the change to the levels: whether there is one. */
static bool
tell_change(smlm_looks_line_t *line, uint32_t levels, uint64_t now)
{
	const uint32_t before = line->levels;
	const uint64_t stood = now - line->changed_at;

	if (levels == before)
		return (false);
	line->levels = levels;
	line->changed_at = now;
	line->rested = false;
	line->told->changed(line, before, levels, stood);
	return (true);
}

/* Looks at every pad once. */
static void
look(smlm_looks_t *looks, uint64_t now)
{
	for (smlm_looks_line_t *line = looks->first; line != NULL;
	    line = line->next) {
		const uint32_t levels = levels_of(looks, line);

#ifdef SMLM_LOOKS_SEED_CHANGE_FIRST
		/* Seeded fault: a change comes first, and its rest is lost. */
		if (tell_change(line, levels, now))
			looks->stirred_at = now;
		tell_rest(line, now);
#else
		tell_rest(line, now);
		if (tell_change(line, levels, now))
			looks->stirred_at = now;
#endif
	}
}

/* Sets the timer for the look that follows the one of now. */
static void
look_again(smlm_looks_t *looks, uint64_t now)
{
#ifdef SMLM_LOOKS_SEED_CATCH_UP
	/* Seeded fault: looks that a late handler missed are made up for. */
	(void)now;
	looks->due += looks->apart;
#else
	looks->due = now + looks->apart;
#endif
#ifdef SMLM_LOOKS_SEED_LOOKS_COUNTED
	/* Seeded fault: a time is a number of looks, whenever each one came. */
	looks->port->alarm(looks, looks->port->clock(looks) + looks->apart);
#else
	looks->port->alarm(looks, looks->due);
#endif
}

/* Ends the looks: from here on the port reports the next change. */
static void
end_looks(smlm_looks_t *looks)
{
	looks->looking = false;
	looks->port->alarm(looks, SMLM_NEVER);
	for (const smlm_looks_line_t *line = looks->first; line != NULL;
	    line = line->next)
		ask_line(looks, line);
}

void
smlm_looks_add(smlm_looks_t *looks, smlm_looks_line_t *line)
{
	const uint32_t before = lock(looks);

	line->next = looks->first;
	line->changed_at = looks->port->clock(looks);
	line->levels = levels_of(looks, line);
	line->rested = false;
	looks->first = line;
	ask_line(looks, line);
	unlock(looks, before);
}

void
smlm_looks_remove(smlm_looks_t *looks, const smlm_looks_line_t *line)
{
	const uint32_t before = lock(looks);
	smlm_looks_line_t **at = &looks->first;

	while (*at != NULL && *at != line)
		at = &(*at)->next;
	if (*at != NULL) {
		*at = line->next;
		forget_line(looks, line);
	}
	if (looks->first == NULL)
		end_looks(looks);
	unlock(looks, before);
}

void
smlm_looks_stop(smlm_looks_t *looks)
{
	const uint32_t before = lock(looks);

	for (const smlm_looks_line_t *line = looks->first; line != NULL;
	    line = line->next)
		forget_line(looks, line);
	looks->first = NULL;
	end_looks(looks);
	unlock(looks, before);
}

/*
 * One report ends the asking for all pads and begins the looks, whatever the pads are
 * by now: a pulse that is over would otherwise leave the next one an interrupt too.  A
 * report that was due already when the looks began, or when the last line went, finds
 * nothing to do.
 */
void
smlm_looks_reported(smlm_looks_t *looks)
{
	const uint32_t before = lock(looks);

	if (!looks->looking && looks->first != NULL) {
		const uint64_t now = looks->port->clock(looks);

#ifndef SMLM_LOOKS_SEED_ASKING_KEPT
		for (const smlm_looks_line_t *line = looks->first; line != NULL;
		    line = line->next)
			forget_line(looks, line);
#endif
		looks->looking = true;
		looks->stirred_at = now;
		look(looks, now);
		look_again(looks, now);
#ifdef SMLM_LOOKS_SEED_NOTHING_FOUND
		/* Seeded fault: a report with no change behind it leaves the rest. */
		if (looks->first->changed_at != now)
			end_looks(looks);
#endif
	}
	unlock(looks, before);
}

/*
 * A handler that was due before the looks ended finds them ended, and one that was due
 * before they began again is early.
 */
void
smlm_looks_due(smlm_looks_t *looks)
{
	const uint32_t before = lock(looks);
#ifdef SMLM_LOOKS_SEED_LOOKS_COUNTED
	const uint64_t now = looks->due;
#else
	const uint64_t now = looks->port->clock(looks);
#endif

#ifdef SMLM_LOOKS_SEED_STALE_TRUSTED
	/* Seeded fault: a handler that comes behind the end begins the looks. */
	looks->looking = true;
#endif
	if (looks->looking && now < looks->due) {
		looks->port->alarm(looks, looks->due);
	} else if (looks->looking) {
		look(looks, now);
		if (now - looks->stirred_at < looks->rest)
			look_again(looks, now);
		else
			end_looks(looks);
	}
	unlock(looks, before);
}
