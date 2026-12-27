/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine, with the end of a process, what follows it, the argument that a
 * spawned one takes and the firing of a timer, a watch or a monitor reported
 * (app_record.h).
 */

#include "app_record.h"

#define	smlm_peers_serve_timer	recorded_serve_timer
#define	smlm_peers_serve_watch	recorded_serve_watch
#define	smlm_peers_take_argument	recorded_take_argument
#define	smlm_peers_end(peers, slot, end)				\
	recorded_end((peers), (slot), (end))
/* Its two uses each have the slot of the process that is called. */
#define	smlm_interpret(process, quantum, stop)				\
	(recorded_call(run->e->apps->peers, slot, (quantum)),		\
	smlm_interpret((process), (quantum), (stop)))
#define	smlm_peers_clean(peers, slot, code)				\
	recorded_clean((peers), (slot), (code))
/*
 * Its one use is the start of an app again, whose record is called a there and
 * has every process prepared.
 */
#define	smlm_sched_wake_marked(sched, app, marks, count)		\
	(recorded_restart(a->peers),					\
	smlm_sched_wake_marked((sched), (app), (marks), (count)))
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
timed_clear(const smlm_peers_t *peers, uint32_t slot, uint64_t clock)
{
	if (!clearing)
		clearing_since = clock;
	clearing = true;
	return (smlm_peers_clear(peers, slot));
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
#define	smlm_peers_clear(peers, slot)					\
	timed_clear((peers), (slot), run->e->clock)
#define	smlm_restarts_end	end_since_clearing
#endif
#ifdef SMLM_RECORD_SEED_APP_WAIT_FROM_FAULT
/*
 * Seeded fault: the wait of an app that starts again counts from the fault that
 * asked for it, and not from the last cleanup.
 */
static uint64_t	faulted_at;

static smlm_after_end_t
timed_end(smlm_restarts_t *r, smlm_end_kind_t how, bool ran, uint64_t clock,
    bool retired, bool app_spent)
{
	if (how == SMLM_END_KIND_FAULT)
		faulted_at = clock;
	return (smlm_restarts_end(r, how, ran, clock, retired, app_spent));
}

static void
wait_from_fault(const smlm_peers_t *peers, uint32_t slot)
{
	const smlm_process_slot_t *s = &peers->slots[slot];
	const uint64_t due = faulted_at + s->restarts->wait;

	smlm_peers_wait_to_restart(peers, slot);
	/* A due time is later than the clock. */
	smlm_peers_set_timer(peers, smlm_slot_restart_entry(s),
	    due > *peers->clock ? due : *peers->clock + 1);
}
#define	smlm_restarts_end		timed_end
#define	smlm_peers_wait_to_restart	wait_from_fault
#endif

#include "engine.c"
