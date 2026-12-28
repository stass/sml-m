/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The text queue, with each text that a process says reported as a host is shown it
 * (app_record.h), before the ring has room for its record or not.
 *
 * SMLM_RECORD_SEED_SAID_WHERE_KEPT plants a fault that the comparison with the
 * evaluator must catch: a text is reported where its record is kept.
 */

#include "app_record.h"
#include "mailbox.h"

static bool	recorded_append(const smlm_peers_t *peers, smlm_mailbox_t *ring,
    const uint8_t *text, uint32_t bytes, uint16_t slot, uint64_t number);

/* Its one use has the peers of the process that speaks. */
#define	smlm_mailbox_append(ring, text, bytes, slot, number)		\
	recorded_append(peers, (ring), (text), (bytes), (slot), (number))
#include "text_queue.c"
#undef smlm_mailbox_append

static bool
recorded_append(const smlm_peers_t *peers, smlm_mailbox_t *ring,
    const uint8_t *text, uint32_t bytes, uint16_t slot, uint64_t number)
{
	const smlm_record_t record = { .first = text, .first_bytes = bytes,
	    .bytes = bytes };
	const uint32_t shown = shown_bytes(&record);

#ifdef SMLM_RECORD_SEED_SAID_WHERE_KEPT
	/* Seeded fault: what the queue decides is seen in the report. */
	const bool kept = smlm_mailbox_append(ring, text, bytes, slot, number);

	if (kept)
		recorded_text(peers, slot, text, shown, shown != bytes);
	return (kept);
#else
	recorded_text(peers, slot, text, shown, shown != bytes);
	return (smlm_mailbox_append(ring, text, bytes, slot, number));
#endif
}
