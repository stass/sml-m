/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a board advertises: advertisement.h.
 *
 * Whether an update is outstanding is no state of its own.  It follows from
 * what is wanted, what was handed over last and whether that was taken.
 */

#include "advertisement.h"
#include "bluetooth_port.h"

/* Whether the data is these bytes. */
static bool
holds(const smlm_advertisement_data_t *data, const uint8_t *bytes,
    uint32_t count)
{
	return (data->present && data->count == count &&
	    __builtin_memcmp(data->bytes, bytes, count) == 0);
}

static bool
is_outstanding(const smlm_advertisement_t *a)
{
	if (!a->taken || a->wanted.present != a->handed.present)
		return (true);
	return (a->wanted.present &&
	    !holds(&a->handed, a->wanted.bytes, a->wanted.count));
}

void
smlm_advertisement_begin(smlm_advertisement_t *a,
    const smlm_advertisement_lines_t *lines)
{
	*a = (smlm_advertisement_t){ .lines = lines };
}

bool
smlm_advertisement_lend_room(smlm_advertisement_t *a, smlm_lent_t *lent)
{
	/* The engine's thread alone looks at what is lent: no lock. */
	if (a->lent)
		return (false);
	a->lent = true;
	*lent = (smlm_lent_t){
		.room = a->room,
		.length = a->lines->data_bytes,
	};
	return (true);
}

void
smlm_advertisement_accept(void *state, uint32_t count)
{
	smlm_advertisement_t *a = state;
	bool changed;

	smlm_bluetooth_lock();
	changed = !holds(&a->wanted, a->room, count);
	if (changed) {
		__builtin_memcpy(a->wanted.bytes, a->room, count);
		a->wanted.count = count;
		a->wanted.present = true;
	}
#ifdef SMLM_ADVERTISEMENT_SEED_EVERY_CALL
	/* Seeded fault: an update for each call, whatever it changes. */
	a->taken = false;
	changed = true;
#endif
	smlm_bluetooth_unlock();
	a->lent = false;
	if (changed)
		smlm_bluetooth_wake();
}

void
smlm_advertisement_discard(void *state)
{
	smlm_advertisement_t *a = state;

	a->lent = false;
}

void
smlm_advertisement_reset(void *state, uint32_t end)
{
	smlm_advertisement_t *a = state;
	bool changed;

	(void)end;
	smlm_bluetooth_lock();
	changed = a->wanted.present;
	a->wanted.present = false;
	smlm_bluetooth_unlock();
	a->lent = false;
	if (changed)
		smlm_bluetooth_wake();
}

const smlm_advertisement_packets_t *
smlm_advertisement_take(smlm_advertisement_t *a, uint64_t now,
    uint64_t *again)
{
	bool due;

	*again = SMLM_NEVER;
	smlm_bluetooth_lock();
	due = is_outstanding(a);
	if (due && now < a->not_before) {
		*again = a->not_before;
		due = false;
	}
	if (due) {
		a->handed = a->wanted;
		a->taken = false;
	}
	smlm_bluetooth_unlock();
	if (!due)
		return (NULL);
#ifndef SMLM_ADVERTISEMENT_SEED_NO_COPY
	smlm_advertisement_lay(a->lines, &a->handed, &a->packets);
#else
	/* Seeded fault: packets of what is wanted by then, not of the copy. */
	smlm_advertisement_lay(a->lines, &a->wanted, &a->packets);
#endif
	return (&a->packets);
}

void
smlm_advertisement_ended(smlm_advertisement_t *a, bool taken, uint64_t now)
{
	smlm_bluetooth_lock();
	a->taken = taken;
#ifdef SMLM_ADVERTISEMENT_SEED_END_SETTLES
	/* Seeded fault: the end of an update settles whatever is wanted. */
	a->handed = a->wanted;
#endif
#ifdef SMLM_ADVERTISEMENT_SEED_REFUSED_SETTLES
	/* Seeded fault: a refused update counts as taken. */
	a->taken = true;
#endif
	smlm_bluetooth_unlock();
	if (!taken)
		a->not_before = now + SMLM_BLUETOOTH_UPDATE_PAUSE_MS;
#ifdef SMLM_ADVERTISEMENT_SEED_NO_PAUSE
	/* Seeded fault: a refused update is tried again at once. */
	a->not_before = now;
#endif
}

void
smlm_advertisement_stopped(smlm_advertisement_t *a)
{
	smlm_bluetooth_lock();
	a->taken = false;
	smlm_bluetooth_unlock();
}

bool
smlm_advertisement_outstanding(smlm_advertisement_t *a)
{
	bool outstanding;

	smlm_bluetooth_lock();
	outstanding = is_outstanding(a);
	smlm_bluetooth_unlock();
	return (outstanding);
}
