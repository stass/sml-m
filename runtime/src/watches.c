/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The watches of devices (watches.h), and the one function by which a driver
 * signals.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "defs.h"
#include "smlmicro.h"
#include "watches.h"

static_assert(SMLM_SHARED_WORDS_NEVER_WAIT,
    "an interrupt handler sets a ready flag: lock-free, or the port's access "
    "functions");

/*
 * Between the steps of an observation, in a build whose test signals there: a
 * driver's context runs whole at each of them.
 */
#ifdef SMLM_WATCHES_INTERRUPTED
void	smlm_watches_interrupted(void);
#define	INTERRUPT()	smlm_watches_interrupted()
#else
#define	INTERRUPT()	((void)0)
#endif

void
smlm_device_ready(smlm_ready_t *ready)
{
#ifdef SMLM_WATCHES_SEED_FLAG_COUNTS
	/* Seeded fault: a count of the signals, which two of them wrap. */
	__atomic_store_n(&ready->signaled, (ready->signaled + 1) % 2,
	    __ATOMIC_RELEASE);
	return;
#endif
	/*
	 * An exchange, where a store would do for one context: of signals from
	 * two cores, whoever clears the flag sees what each published, since
	 * an exchange keeps the order that it finds and a store ends it.
	 */
	(void)__atomic_exchange_n(&ready->signaled, 1, __ATOMIC_RELEASE);
}

/*
 * Whether the flag was set, which it is not any more.  The exchange reads the
 * last signal, so what was published before any signal that it clears is seen
 * from here on; a flag that is not set costs one load.
 */
static bool
taken(smlm_ready_t *ready)
{
	if (__atomic_load_n(&ready->signaled, __ATOMIC_RELAXED) == 0) {
#ifdef SMLM_WATCHES_SEED_CLEARED_UNSEEN
		/* Seeded fault: a flag set since the look is cleared unseen. */
		INTERRUPT();
		__atomic_store_n(&ready->signaled, 0, __ATOMIC_RELAXED);
#endif
		return (false);
	}
	INTERRUPT();
	(void)__atomic_exchange_n(&ready->signaled, 0, __ATOMIC_ACQUIRE);
	return (true);
}

/* Owes nothing to the watch of held any more. */
static void
drop(smlm_watches_t *w, smlm_held_t *held)
{
	if (!held->owed)
		return;
	held->owed = false;
	w->count--;
}

bool
smlm_watches_observe(smlm_watches_t *w)
{
	for (smlm_held_t *held = w->bound->first; held != NULL;
	    held = held->after) {
		if (held->ready == NULL)
			continue;
		INTERRUPT();
		if (!taken(held->ready))
			continue;
		INTERRUPT();
		if (held->watch == 0 || held->owed)
			continue;
		held->owed = true;
		w->count++;
	}
	INTERRUPT();
	return (w->count != 0);
}

const smlm_held_t *
smlm_watches_take(smlm_watches_t *w)
{
	const smlm_held_t *served = w->served;
	smlm_held_t *held = served == NULL ? NULL : served->after;

	/* Not reached: the source is ready only while a delivery is owed. */
	if (w->count == 0)
		__builtin_trap();
#ifdef SMLM_WATCHES_SEED_FIRST_ALWAYS
	/* Seeded fault: the first device that is owed one is served. */
	held = NULL;
#endif
	while (held == NULL || !held->owed)
		held = held == NULL ? w->bound->first : held->after;
	drop(w, held);
	w->served = held;
	return (held);
}

void
smlm_watches_set(smlm_watches_t *w, smlm_held_t *held, uint32_t registration)
{
	drop(w, held);
	held->watch = (uint16_t)(registration + 1);
}

void
smlm_watches_end(smlm_watches_t *w, smlm_held_t *held, uint32_t registration)
{
	if (held->watch != registration + 1)
		return;
	drop(w, held);
	held->watch = 0;
}
