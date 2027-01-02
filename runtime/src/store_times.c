/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "store_times.h"

#include "smlm_store.h"
#include "smlmicro.h"
#include "ticks.h"

static uint64_t
ticks_of_ms(uint32_t ms, uint32_t hz)
{
	return (smlm_ticks((uint64_t)ms * 1000, hz));
}

smlm_store_times_t
smlm_store_times_begin(uint32_t hz, uint32_t pace_ms)
{
	return ((smlm_store_times_t){
#ifndef SMLM_STORE_SEED_NO_REST
		.rest = ticks_of_ms(SMLM_STORE_REST_MS, hz),
#else
		/* Seeded fault: a save is due at once. */
		.rest = 0,
#endif
		.latest = ticks_of_ms(SMLM_STORE_LATEST_MS, hz),
		.pace = ticks_of_ms(pace_ms, hz),
	});
}

void
smlm_store_times_changed(smlm_store_times_t *times, uint64_t now)
{
	if (!times->owed)
		times->first_change = now;
	times->last_change = now;
	times->owed = true;
}

/* When what has changed has rested, or has waited for that as long as it may. */
static uint64_t
quiet_at(const smlm_store_times_t *times)
{
	const uint64_t rested = smlm_instant(times->last_change, times->rest);
	const uint64_t latest = smlm_instant(times->first_change, times->latest);

	return (rested < latest ? rested : latest);
}

/* From when on the allowance holds a write: once it lacks one less than all. */
static uint64_t
affords_at(const smlm_store_times_t *times)
{
	const uint64_t lacking = (SMLM_STORE_ALLOWANCE - 1) * times->pace;

	return (times->full_at > lacking ? times->full_at - lacking : 0);
}

uint64_t
smlm_store_times_due(const smlm_store_times_t *times)
{
	const uint64_t quiet = quiet_at(times), affords = affords_at(times);

	if (!times->owed)
		return (SMLM_NEVER);
	return (quiet > affords ? quiet : affords);
}

void
smlm_store_times_write(smlm_store_times_t *times, uint64_t now)
{
#ifndef SMLM_STORE_SEED_NOT_CHARGED
	const uint64_t charge = times->pace;
#else
	/* Seeded fault: a write costs the allowance nothing. */
	const uint64_t charge = 0;
#endif

#ifndef SMLM_STORE_SEED_WAITED_SET_BACK
	times->waited = times->waited || affords_at(times) > quiet_at(times);
#else
	/* Seeded fault: a save that did not wait takes back that one did. */
	times->waited = affords_at(times) > quiet_at(times);
#endif
	times->owed = false;
	times->full_at = smlm_instant(times->full_at > now ? times->full_at :
	    now, charge);
}
