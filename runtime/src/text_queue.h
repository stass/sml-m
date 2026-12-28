/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The text queue of an app: what its processes say, kept until the host takes it
 * (smlmicro.h).
 *
 * It is the ring of a mailbox without markers.  A record takes a message's place
 * there: the text where a message has its encoding, the slot of the process that
 * said it where a message has its sender, and the record's number where a message
 * has its arrival time.  The number is the count of the records that the app said
 * before this one, kept or not, so the numbers of two neighbors tell how many
 * between them were not kept.
 *
 * The queue ends where the app's peers begin, its ring before its figures, so an
 * app without one holds no word for it but smlm_peers_t.speaks, which stands in
 * a byte that the peers have to spare.  Its type is known to text_queue.c alone:
 * a load makes a queue, a step appends to it, and only the host's take, which no
 * other source of the runtime names, reads one.
 */

#ifndef SMLM_TEXT_QUEUE_H
#define SMLM_TEXT_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "object.h"
#include "peers.h"

/* The bytes of a queue whose ring has ring_bytes bytes. */
size_t		smlm_text_queue_bytes(uint32_t ring_bytes);

/*
 * The most slots of an app that has a queue: a record names its speaker's in the
 * 16 bits of a message's sender.
 */
#define	SMLM_TEXT_SPEAKERS_MAX	(UINT16_MAX + UINT32_C(1))

/*
 * Makes an empty queue in the smlm_text_queue_bytes(ring_bytes) bytes before
 * peers, whose app has one from then on.  ring_bytes is in whole words.
 */
void		smlm_text_queue_init(smlm_peers_t *peers, uint32_t ring_bytes);

/*
 * The process of slot slot, whose object memory is objects, says the text of the
 * view at view: an owner, a bit offset and a bit length.  False, saying nothing,
 * where the view is of no bits that its owner has, whatever the queue holds.  A
 * record keeps SMLM_ISA_TEXT_KEPT_BYTES bytes at most, copied once; one that the
 * queue has no room for is counted alone.  peers is NULL for a process that is
 * alone, whose text nobody could take.
 */
[[nodiscard]] bool	smlm_text_say(const smlm_peers_t *peers, uint32_t slot,
    const smlm_objects_t *objects, const uint32_t view[3]);

#ifdef SMLM_STEPS_SEED_SAID_FREE_WHEN_FULL
/* Whether the app's queue holds a record, for a price that depends on it. */
bool		smlm_text_full(const smlm_peers_t *peers);
#endif

#endif /* !SMLM_TEXT_QUEUE_H */
