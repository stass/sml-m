/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's side of the values that a board keeps without power: what the store names
 * (store_range.h), carried out on the flash within the call (flash.h).
 *
 * The loop has one operation for each run of the engine: so the engine runs, the watchdog
 * is fed and the handlers are served between any two.
 */

#ifndef SMLM_RP2_KEEP_H
#define	SMLM_RP2_KEEP_H

#include <stdint.h>

#include "rp2.h"
#include "smlmicro.h"
#include "store_devices.h"
#include "store_range.h"

/*
 * What the one program of a ready-made firmware keeps, which the board's entry finds here
 * (board.h): null until there is room, and for good where the program keeps nothing.
 */
extern smlm_store_devices_t	*smlm_rp2_kept;

/*
 * smlm_rp2_take_drivers() for a firmware that keeps values: the arena for a program that
 * names no kind but those in named.  One that names a kept value has the room of
 * smlm_rp2_kept taken from the arena's front and opened (smlm_store_devices_open()), and
 * every other program has the whole.
 */
smlm_arena_t	smlm_rp2_keep_take(uint32_t named);

/*
 * Reads what was kept into the values of a store that has begun, in front of the program's
 * first run.  Without a value, and for a store that never began, it reads nothing.
 */
void	smlm_rp2_keep_start(smlm_store_devices_t *kept);

/* Carries out the store's next operation, if one is due at now. */
void	smlm_rp2_keep_next(smlm_store_devices_t *kept, uint64_t now);

/*
 * A run of the engine, and in front of it an operation of the store, if one is due.  The
 * run's result, whose wake is the store's where that has more to do before.  Inline, for the
 * frame of a function that is called here would take its part of the stack in every run.
 */
static inline smlm_result_t
smlm_rp2_keep_run(smlm_store_devices_t *kept, smlm_engine_t *engine, uint32_t fuel)
{
	smlm_result_t result;
	uint64_t due;

	smlm_rp2_keep_next(kept, smlm_rp2_now_us());
	result = smlm_run(engine, fuel, SMLM_NEVER);
	/* What the run has set is owed from here on. */
	due = smlm_store_wake(&kept->store);
	if (due < result.wake)
		result.wake = due;
	return (result);
}

#endif /* !SMLM_RP2_KEEP_H */
