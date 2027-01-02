/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's side of a board that keeps values and a log of rows: of what the store and the
 * log name next, one at a time and in turn (range_turn.h), each operation is carried out on
 * the writer's own range of the flash within the call (flash.h).  A firmware that keeps
 * values alone has keep.h and links nothing of this.
 *
 * The loop has one operation of either for each run of the engine.  The values are read in
 * front of the program's first run, by smlm_rp2_keep_start(); the log reads its range
 * behind that, a page to a pass.
 */

#ifndef SMLM_RP2_KEEP_ROWS_H
#define	SMLM_RP2_KEEP_ROWS_H

#include <stdint.h>

#include "keep.h"
#include "range_turn.h"
#include "rp2.h"
#include "rows_log.h"
#include "smlmicro.h"
#include "store_devices.h"

/* A caller reads nothing of it, but when turn has more to do (smlm_range_turn_wake). */
typedef struct smlm_rp2_keep_rows {
	smlm_range_turn_t	 turn;
	smlm_store_devices_t	*kept;
} smlm_rp2_keep_rows_t;

/*
 * A start, whose values smlm_rp2_keep_start() has read.  rows is a log that has begun, over
 * SMLM_RP2_FLASH_ROWS_UNITS units, or NULL for a program without a table.
 */
static inline void
smlm_rp2_keep_rows_begin(smlm_rp2_keep_rows_t *both, smlm_store_devices_t *kept,
    smlm_rows_log_t *rows)
{
	*both = (smlm_rp2_keep_rows_t){ .turn = { .store = &kept->store,
	    .rows = rows }, .kept = kept };
}

/* Carries out the next operation of the store or of the log, if one is due at now. */
void	smlm_rp2_keep_rows_next(smlm_rp2_keep_rows_t *both, uint64_t now);

/*
 * A run of the engine, and in front of it an operation, if one is due.  The run's result,
 * whose wake is the store's or the log's where either has more to do before.  Inline for
 * the same reason as smlm_rp2_keep_run().
 */
static inline smlm_result_t
smlm_rp2_keep_rows_run(smlm_rp2_keep_rows_t *both, smlm_engine_t *engine,
    uint32_t fuel)
{
	smlm_result_t result;
	uint64_t due;

	smlm_rp2_keep_rows_next(both, smlm_rp2_now_us());
	result = smlm_run(engine, fuel, SMLM_NEVER);
	/* What the run has set or added is owed from here on. */
	due = smlm_range_turn_wake(&both->turn);
	if (due < result.wake)
		result.wake = due;
	return (result);
}

#endif /* !SMLM_RP2_KEEP_ROWS_H */
