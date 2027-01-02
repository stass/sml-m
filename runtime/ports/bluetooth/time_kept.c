/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The debt of time: time_kept.h. */

#include "time_kept.h"

#include "smlm_bluetooth.h"

enum { SHARES = SMLM_BLUETOOTH_KEPT_SHARES };

void
smlm_time_kept_begin(smlm_time_kept_t *kept, uint32_t ticks_a_second, uint32_t now)
{
	*kept = (smlm_time_kept_t){ .since = now,
	    .most = (uint32_t)((uint64_t)ticks_a_second * SMLM_BLUETOOTH_KEPT_MOST_US /
	    1000000) };
}

static bool
is_kept(const smlm_time_kept_t *kept)
{
#ifndef SMLM_TIME_KEPT_SEED_THREADS_ALONE
	return (kept->interrupts > 0 || kept->is_above);
#else
	/* Seeded fault: a packet that no thread is told of costs nothing. */
	return (kept->interrupts == 0 && kept->is_above);
#endif
}

/* Counts the time up to now, in all of which the same thing ran. */
static void
count(smlm_time_kept_t *kept, uint32_t now)
{
	const uint32_t passed = now - kept->since;

	kept->since = now;
	if (is_kept(kept))
		kept->owed += (uint64_t)SHARES * passed;
	kept->owed -= kept->owed < passed ? kept->owed : passed;
	if (kept->owed < kept->least)
		kept->least = kept->owed;
	if (kept->owed - kept->least >= (uint64_t)SHARES * kept->most)
		kept->is_spent = true;
	else if (kept->owed == 0)
		kept->is_spent = false;
}

void
smlm_time_kept_interrupt_begins(smlm_time_kept_t *kept, uint32_t now)
{
	count(kept, now);
	kept->interrupts++;
}

void
smlm_time_kept_interrupt_ends(smlm_time_kept_t *kept, uint32_t now)
{
	count(kept, now);
	kept->interrupts--;
}

void
smlm_time_kept_thread_runs(smlm_time_kept_t *kept, uint32_t now, bool is_above)
{
	count(kept, now);
	kept->is_above = is_above;
}

void
smlm_time_kept_listens(smlm_time_kept_t *kept, uint32_t now)
{
	count(kept, now);
#ifndef SMLM_TIME_KEPT_SEED_START_SPENDS
	/* Seeded fault: without this, a start of the receiver can be its end. */
	kept->least = kept->owed;
	kept->is_spent = false;
#endif
}

uint32_t
smlm_time_kept_wait(smlm_time_kept_t *kept, uint32_t now)
{
	count(kept, now);
	if (!kept->is_spent)
		return (0);
	return (kept->owed < UINT32_MAX ? (uint32_t)kept->owed : UINT32_MAX);
}
