/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What may be kept from the engine's thread by all that stands above it, before the radio
 * has to stop listening: a debt.  Time that is kept is owed, and all the time that passes
 * pays off its share, one part in SMLM_BLUETOOTH_KEPT_SHARES.  The debt is never below
 * nothing, so a quiet hour saves up for no flood.  Once it has grown by the most, the debtor is spent until all of it is paid.
 *
 * To listen again keeps the engine's thread as well, and is owed like the rest.  But what the
 * debt may grow by counts from behind it, or else a start that costs more than the most would
 * be the end of listening for good.  So the debt is at most that of a start, the most and
 * what it takes to stop, where the radio begins to listen only with nothing owed: a start
 * before that is granted the most anew.
 *
 * Only time is counted here, whatever it was kept for, and no report of the radio.  The
 * port says what runs from a moment of its clock on, and lets no two calls meet.
 */

#ifndef SMLM_BLUETOOTH_TIME_KEPT_H
#define	SMLM_BLUETOOTH_TIME_KEPT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct smlm_time_kept {
	uint32_t	since;		/* the moment up to which all is counted */
	uint32_t	interrupts;	/* that have begun and not ended, one within another */
	bool		is_above;	/* the thread that runs stands above the engine's */

	uint32_t	most;		/* that the debt may grow by, in ticks */
	uint64_t	owed;		/* in shares of a tick, so that no part is lost */
	uint64_t	least;		/* that was owed since listening began */
	bool		is_spent;
} smlm_time_kept_t;

/* The clock counts on from its last tick to 0. */
void	smlm_time_kept_begin(smlm_time_kept_t *kept, uint32_t ticks_a_second,
	    uint32_t now);

void	smlm_time_kept_interrupt_begins(smlm_time_kept_t *kept, uint32_t now);
void	smlm_time_kept_interrupt_ends(smlm_time_kept_t *kept, uint32_t now);
void	smlm_time_kept_thread_runs(smlm_time_kept_t *kept, uint32_t now,
	    bool is_above);

/* The radio has begun to listen, at whatever cost: the debtor is not spent by it. */
void	smlm_time_kept_listens(smlm_time_kept_t *kept, uint32_t now);

/* The ticks until all is paid, if nothing more is kept; 0 where the debtor is not spent. */
uint32_t	smlm_time_kept_wait(smlm_time_kept_t *kept, uint32_t now);

#endif /* !SMLM_BLUETOOTH_TIME_KEPT_H */
