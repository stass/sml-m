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
is_outstanding(const smlm_advertising_t *advertising)
{
	const smlm_advertisement_t *a = advertising->advertisement;

	if (!advertising->taken)
		return (true);
	if (a == NULL)
		return (false);
	if (a->wanted.present != a->handed.present)
		return (true);
	return (a->wanted.present &&
	    !holds(&a->handed, a->wanted.bytes, a->wanted.count));
}

void
smlm_advertisement_begin(smlm_advertisement_t *a, uint32_t most)
{
	*a = (smlm_advertisement_t){ .most = most };
}

void
smlm_advertising_begin(smlm_advertising_t *advertising, smlm_advertisement_t *a)
{
	*advertising = (smlm_advertising_t){ .advertisement = a };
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
		.length = a->most,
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
	a->handed.present = false;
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

const smlm_advertisement_data_t *
smlm_advertising_take(smlm_advertising_t *advertising, uint64_t now,
    uint64_t *again)
{
	static const smlm_advertisement_data_t none;
	smlm_advertisement_t *a = advertising->advertisement;
	bool due;

	*again = SMLM_NEVER;
	smlm_bluetooth_lock();
	due = is_outstanding(advertising);
	if (due && now < advertising->not_before) {
		*again = advertising->not_before;
		due = false;
	}
	if (due) {
		if (a != NULL)
			a->handed = a->wanted;
		advertising->taken = false;
	}
	smlm_bluetooth_unlock();
	if (!due)
		return (NULL);
	if (a == NULL)
		return (&none);
#ifndef SMLM_ADVERTISEMENT_SEED_NO_COPY
	return (&a->handed);
#else
	/* Seeded fault: packets of what is wanted by then, not of the copy. */
	return (&a->wanted);
#endif
}

void
smlm_advertising_ended(smlm_advertising_t *advertising, bool taken, uint64_t now)
{
	smlm_bluetooth_lock();
	advertising->taken = taken;
#ifdef SMLM_ADVERTISEMENT_SEED_END_SETTLES
	/* Seeded fault: the end of an update settles whatever is wanted. */
	if (advertising->advertisement != NULL)
		advertising->advertisement->handed =
		    advertising->advertisement->wanted;
#endif
#ifdef SMLM_ADVERTISEMENT_SEED_REFUSED_SETTLES
	/* Seeded fault: a refused update counts as taken. */
	advertising->taken = true;
#endif
	smlm_bluetooth_unlock();
	if (!taken)
		advertising->not_before = now + SMLM_BLUETOOTH_UPDATE_PAUSE_MS;
#ifdef SMLM_ADVERTISEMENT_SEED_NO_PAUSE
	/* Seeded fault: a refused update is tried again at once. */
	advertising->not_before = now;
#endif
}

void
smlm_advertising_stopped(smlm_advertising_t *advertising)
{
	smlm_bluetooth_lock();
	advertising->taken = false;
	smlm_bluetooth_unlock();
}

bool
smlm_advertising_outstanding(smlm_advertising_t *advertising)
{
	bool outstanding;

	smlm_bluetooth_lock();
	outstanding = is_outstanding(advertising);
	smlm_bluetooth_unlock();
	return (outstanding);
}
