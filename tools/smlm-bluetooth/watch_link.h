/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The link to one watch, as decisions alone: what its radio is told to do and when
 * the program ends, from what the radio, smlm and the clock say.  central.c has the
 * radio of the system.
 *
 *  1. Once the radio is on, it looks for a watch that says the console's service.
 *     The first that is found is taken, unless another one is found within a
 *     moment.
 *  2. The watch is linked, and its console subscribed to.
 *  3. What it says goes to smlm as it comes, and what smlm sends goes to it, a
 *     write behind the answer to the one before.
 *  4. A link that ends is made again with the same watch, for a stated time.  What
 *     smlm sends while there is none is dropped, and so is what waited: a line never
 *     begins on one link and goes on on another.
 *
 * Times are in milliseconds.
 */

#ifndef SMLM_WATCH_LINK_H
#define SMLM_WATCH_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../smlm/watch_end.h"

/* The radio, and what is on its other side.  A peer is known by its address. */
typedef struct watch_radio watch_radio_t;

struct watch_radio {
	void	*context;
	void	(*scan)(void *context);
	/* Ends the search, and links and subscribes to the peer. */
	void	(*connect)(void *context, void *peer);
	/* One write, whose answer watch_link_written() tells. */
	void	(*write)(void *context, const uint8_t *bytes, size_t count);
	/* Hands smlm what the watch said. */
	void	(*tell)(void *context, const uint8_t *bytes, size_t count);
	/* The program's end; nothing is called after it. */
	void	(*end)(void *context, watch_end_t end);
};

typedef enum watch_stage {
	WATCH_STARTING,		/* the radio has not said how it is */
	WATCH_SCANNING,
	WATCH_LINKING,
	WATCH_LINKED,
	WATCH_OVER,
} watch_stage_t;

/* What smlm sends waits here: a few of its lines, though it sends one at a time. */
#define	WATCH_QUEUE	4096

/*
 * ends is when the stage does.  parted: the peer is to be connected to with the next
 * tick.  Of the count bytes that wait, the first under_way are being written; room
 * is the longest write, and 0 to a console that takes none.
 */
typedef struct watch_link watch_link_t;

struct watch_link {
	const watch_radio_t	*radio;
	watch_stage_t		 stage;
	int64_t			 ends;
	void			*peer;
	bool			 parted;
	size_t			 room;
	size_t			 under_way;
	size_t			 count;
	uint8_t			 queue[WATCH_QUEUE];
};

typedef enum watch_radio_state {
	WATCH_RADIO_ON,
	WATCH_RADIO_OFF,	/* or this computer has none */
	WATCH_RADIO_REFUSED,	/* this program may not use it */
	WATCH_RADIO_UNKNOWN,	/* not yet, or the system starts it anew */
} watch_radio_state_t;

void	watch_link_begin(watch_link_t *l, const watch_radio_t *radio, int64_t now);
void	watch_link_radio(watch_link_t *l, watch_radio_state_t state, int64_t now);
void	watch_link_found(watch_link_t *l, void *peer, int64_t now);

/* The console is subscribed to, and takes writes of up to room bytes, or none. */
void	watch_link_ready(watch_link_t *l, size_t room);

/* The peer has no console: it is no start of the watch that serves one. */
void	watch_link_unserved(watch_link_t *l);

/* The link ended, or could not be made. */
void	watch_link_lost(watch_link_t *l, int64_t now);
void	watch_link_said(watch_link_t *l, const uint8_t *bytes, size_t count);

/* The write that was under way was answered, or refused. */
void	watch_link_written(watch_link_t *l, bool taken);

/* What smlm sent; none is the end of smlm's side. */
void	watch_link_input(watch_link_t *l, const uint8_t *bytes, size_t count);

/* To be called several times a second. */
void	watch_link_tick(watch_link_t *l, int64_t now);

#endif /* !SMLM_WATCH_LINK_H */
