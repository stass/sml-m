/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store (store_range.h) and the log of rows (rows_log.h) of one board, whose memory
 * carries out one operation at a time: a loop asks here for the next operation of either,
 * and for the instant until which it may sleep.  Nothing here performs an operation.
 *
 * Where both have an operation that is due, it is the turn of the one that did not have the
 * last.  So either waits for one operation of the other's at the most, the one under way
 * among them, and for none where the other has none that is due.
 *
 * A start reads both ranges in turn too.  The program runs once the store has read its own,
 * and the rest of the rows' is read between its runs.
 *
 * A firmware that has only one of the two asks that one, by functions of the same shape,
 * and links nothing of the other.
 *
 * Freestanding, with no static state.
 */

#ifndef SMLM_RANGE_TURN_H
#define	SMLM_RANGE_TURN_H

#include <stdbool.h>
#include <stdint.h>

#include "range_op.h"
#include "rows_log.h"
#include "store_range.h"

typedef enum smlm_range_owner {
	SMLM_RANGE_OWNER_STORE,
	SMLM_RANGE_OWNER_ROWS,
} smlm_range_owner_t;

/* An operation, and the range that its unit and its slot count in. */
typedef struct smlm_range_turn_op {
	smlm_range_owner_t	owner;	/* says nothing where op is none */
	smlm_range_op_t		op;
} smlm_range_turn_op_t;

/*
 * A start sets store and rows, each to one that has begun or to NULL where the program has
 * none, and the rest to 0.
 */
typedef struct smlm_range_turn {
	smlm_store_t		*store;
	smlm_rows_log_t		*rows;
	smlm_range_owner_t	 last;		/* who had the last operation */
	bool			 is_out;	/* and it has not ended */
} smlm_range_turn_t;

/*
 * The next operation, which is then out; SMLM_RANGE_NOTHING while one is, or when nothing
 * is to be done yet.
 */
smlm_range_turn_op_t	smlm_range_turn_next(smlm_range_turn_t *turn,
			    uint64_t now);

/*
 * The instant for which smlm_range_turn_next waits, if no value changes and no row comes
 * until then, which may be past; SMLM_NEVER while an operation is out or none is owed.
 */
uint64_t	smlm_range_turn_wake(const smlm_range_turn_t *turn);

/* The operation that is out has ended: called only while one is. */
void	smlm_range_turn_ended(smlm_range_turn_t *turn, bool succeeded);

#endif /* !SMLM_RANGE_TURN_H */
