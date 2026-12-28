/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What an app's processes say, and the host's take of it: text_queue.h.
 *
 * Each SMLM_TEXT_SEED_ macro plants a fault that test_text_queue.c must catch: a
 * record of BYTE_SHORT less, or of the first slot's process whoever spoke; one
 * COPIED_TWICE; a refused one that is not counted; a view that is tested only
 * where the queue is empty; a cut between the bytes of a character; a loss at the
 * end that no item tells; and a release of what the host was not shown.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "engine.h"
#include "mailbox.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlmicro.h"
#include "text_queue.h"

/*
 * said counts the records of the app, kept or not.  The host was told of those
 * numbered below told, and marked is what said was at its mark.
 */
typedef struct text_queue {
	uint64_t	said;
	uint64_t	told;
	uint64_t	marked;
	smlm_mailbox_t	ring;
} text_queue_t;

/* The bytes of a character of UTF-8 behind its first: 10xxxxxx. */
#define	IS_CONTINUATION(byte)	(((byte) & 0xC0) == 0x80)
#define	MOST_CONTINUATIONS	3u

static_assert(alignof(smlm_peers_t) % alignof(text_queue_t) == 0,
    "a queue that ends where the peers begin is aligned");
static_assert(SMLM_ISA_TEXT_KEPT_BYTES == SMLM_ISA_TEXT_SHOWN_BYTES + 1,
    "a record of more bytes than are shown is one that was cut");
static_assert(SMLM_TEXT_SHOWN_BYTES == SMLM_ISA_TEXT_SHOWN_BYTES,
    "the host is told the bound of an item's text");

/*
 * The queue of the app of peers, or NULL where it has none.  A step may not write
 * the peers, but may write the queue before them; its place is computed, since a
 * pointer to it would be a word in every app that says nothing.
 */
static text_queue_t *
queue_of(const smlm_peers_t *peers)
{
	if (peers == NULL || !peers->speaks)
		return (NULL);
	return ((void *)((uintptr_t)peers - sizeof(text_queue_t)));
}

size_t
smlm_text_queue_bytes(uint32_t ring_bytes)
{
	return (ring_bytes + sizeof(text_queue_t));
}

void
smlm_text_queue_init(smlm_peers_t *peers, uint32_t ring_bytes)
{
	const uint32_t words = ring_bytes / SMLM_IMAGE_WORD_BYTES;
	text_queue_t *q;

	peers->speaks = true;
	q = queue_of(peers);
	*q = (text_queue_t){ .said = 0 };
	smlm_mailbox_init(&q->ring, (uint32_t *)(void *)q - words, words, 0);
}

bool
smlm_text_say(const smlm_peers_t *peers, uint32_t slot,
    const smlm_objects_t *objects, const uint32_t view[3])
{
	text_queue_t *q = queue_of(peers);
	/* A record of no bytes is read from nowhere, and still has an address. */
	const uint8_t *text = (const uint8_t *)view;
	uint32_t bytes = view[2] / 8;
	smlm_bit_source_t owner;
#ifdef SMLM_TEXT_SEED_COPIED_TWICE
	uint8_t copy[SMLM_ISA_TEXT_KEPT_BYTES];
#endif

#ifdef SMLM_TEXT_SEED_VIEW_BEHIND_ROOM
	/* Seeded fault: a view is not tested while the queue holds a record. */
	if (q != NULL && q->ring.messages != 0) {
		q->said++;
		return (true);
	}
#endif
	if (view[2] != 0) {
		if (objects == NULL)
			return (false);
		owner = smlm_string_bits(objects, view[0]);
		if (view[1] > owner.extent || view[2] > owner.extent - view[1])
			return (false);
		text = owner.bytes + view[1] / 8;
	}
	if (q == NULL)
		return (true);
	if (bytes > SMLM_ISA_TEXT_KEPT_BYTES)
		bytes = SMLM_ISA_TEXT_KEPT_BYTES;
#ifdef SMLM_TEXT_SEED_BYTE_SHORT
	/* Seeded fault: a record loses the last byte of its text. */
	bytes -= bytes != 0;
#endif
#ifdef SMLM_TEXT_SEED_FIRST_SPEAKS
	/* Seeded fault: every text is said by the first process. */
	slot = 0;
#endif
#ifdef SMLM_TEXT_SEED_COPIED_TWICE
	/* Seeded fault: a text is copied on its way to the ring. */
	__builtin_memcpy(copy, text, bytes);
	text = copy;
#endif
	if (!smlm_mailbox_append(&q->ring, text, bytes, (uint16_t)slot,
	    q->said)) {
		/* Counted all the same: the number not shown tells of it. */
#ifdef SMLM_TEXT_SEED_REFUSED_UNCOUNTED
		/* Seeded fault: a text without room is not counted. */
		return (true);
#endif
	}
	q->said++;
	return (true);
}

#ifdef SMLM_STEPS_SEED_SAID_FREE_WHEN_FULL
bool
smlm_text_full(const smlm_peers_t *peers)
{
	const text_queue_t *q = queue_of(peers);

	return (q != NULL && q->ring.messages != 0);
}
#endif

/* The queue of app in e, or NULL. */
static text_queue_t *
queue_in(const smlm_engine_t *e, smlm_app_id_t app)
{
	return (queue_of(smlm_engine_peers(e, app.number - 1)));
}

/*
 * The bytes of the record that are shown: all of them, or, where it was cut, those
 * up to the end of the last whole character within the bound.  The byte at the
 * bound says whether a character ends there; one that goes on there began in the
 * three bytes before it, or the bytes are no text.
 */
static uint32_t
shown_bytes(const smlm_record_t *r)
{
	uint32_t at = SMLM_ISA_TEXT_SHOWN_BYTES;

	if (r->bytes <= SMLM_ISA_TEXT_SHOWN_BYTES)
		return (r->bytes);
#ifdef SMLM_TEXT_SEED_CUT_ANYWHERE
	/* Seeded fault: a text is cut within a character. */
	return (at);
#endif
	while (at > SMLM_ISA_TEXT_SHOWN_BYTES - MOST_CONTINUATIONS &&
	    IS_CONTINUATION(at < r->first_bytes ? r->first[at] :
	    r->second[at - r->first_bytes]))
		at--;
	return (at);
}

bool
smlm_text_next(const smlm_engine_t *e, smlm_app_id_t app, smlm_text_item_t *out)
{
	const text_queue_t *q = queue_in(e, app);
	smlm_mailbox_head_t head;
	uint32_t shown;

	if (q == NULL)
		return (false);
	*out = (smlm_text_item_t){ .kind = SMLM_TEXT_NOTHING, .said = q->said,
	    .marked = q->marked };
	if (smlm_mailbox_head(&q->ring, &head) != SMLM_MAILBOX_EMPTY) {
		shown = shown_bytes(&head.record);
		out->kind = SMLM_TEXT_RECORD;
		out->number = head.arrival;
		out->process = head.sender;
		out->first = head.record.first;
		out->second = head.record.second;
		out->first_bytes = shown < head.record.first_bytes ? shown :
		    head.record.first_bytes;
		out->second_bytes = shown - out->first_bytes;
		out->cut = shown != head.record.bytes;
#ifndef SMLM_TEXT_SEED_COUNT_UNSAID
	/* Seeded fault: texts without room behind the last record are not told. */
	} else if (q->told != q->said) {
		out->kind = SMLM_TEXT_COUNT;
#endif
	}
	return (true);
}

bool
smlm_text_release(smlm_engine_t *e, smlm_app_id_t app, uint64_t count)
{
	text_queue_t *q = queue_in(e, app);
	smlm_mailbox_head_t head;
	bool kept;

	if (q == NULL)
		return (false);
	kept = smlm_mailbox_head(&q->ring, &head) != SMLM_MAILBOX_EMPTY;
#ifndef SMLM_TEXT_SEED_RELEASED_UNSHOWN
	/* Seeded fault: a release beyond the item shown is taken. */
	if (count > (kept ? head.arrival + 1 : q->said) || count < q->told)
		return (false);
#endif
	if (kept && head.arrival < count)
		smlm_mailbox_remove(&q->ring);
	q->told = count;
	return (true);
}

void
smlm_text_mark(smlm_engine_t *e, smlm_app_id_t app)
{
	text_queue_t *q = queue_in(e, app);

	if (q != NULL)
		q->marked = q->said;
}
