/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine, with the end of a process, what follows it and the firing of a
 * timer or a watch reported (app_record.h).
 */

#include "app_record.h"

#define	smlm_peers_serve_timer	recorded_serve_timer
#define	smlm_peers_serve_watch	recorded_serve_watch
/*
 * Stands in the scope of the engine's one end of a process, for the number of
 * its slot, which the slot does not hold.
 */
#define	smlm_process_slot_end(slot, end)				\
	recorded_end(index, (slot), (end))
/* Its two uses each have the slot of the process that is called. */
#define	smlm_interpret(process, quantum, stop)				\
	(recorded_call(run->e->apps->peers, slot, (quantum)),		\
	smlm_interpret((process), (quantum), (stop)))
#define	smlm_peers_clean(peers, slot, code)				\
	recorded_clean((peers), (slot), (code))
#ifdef SMLM_RECORD_SEED_ALLOWANCE_SHORT
/* Seeded fault: a slot has one restart fewer than its class states. */
static smlm_after_end_t
short_allowance(smlm_restarts_t *r, smlm_end_kind_t how, bool ran,
    uint64_t clock, bool retired, bool app_spent)
{
	smlm_after_end_t after;

	r->limit--;
	after = smlm_restarts_end(r, how, ran, clock, retired, app_spent);
	r->limit++;
	return (after);
}
#define	smlm_restarts_end	short_allowance
#endif
#ifdef SMLM_RECORD_SEED_ALIVE_FROM_BEGINNING
/*
 * Seeded fault: the clearing of its stack counts as time that a process was
 * alive.  It is for an app with one slot that restarts.
 */
static bool	clearing;
static uint64_t	clearing_since;

static bool
timed_clear(smlm_process_slot_t *s, uint64_t clock)
{
	if (!clearing)
		clearing_since = clock;
	clearing = true;
	return (smlm_peers_clear(s));
}

static smlm_after_end_t
end_since_clearing(smlm_restarts_t *r, smlm_end_kind_t how, bool ran,
    uint64_t clock, bool retired, bool app_spent)
{
	if (clearing)
		r->since = clearing_since;
	clearing = false;
	return (smlm_restarts_end(r, how, ran, clock, retired, app_spent));
}
#define	smlm_peers_clear(slot)	timed_clear((slot), run->e->clock)
#define	smlm_restarts_end	end_since_clearing
#endif

#include "engine.c"
