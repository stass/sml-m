/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store on a range of flash: what a start reads, and the order of the operations by
 * which the program's values outlast a loss of power at any instant.  It performs none:
 * it names the next one and is told how it ended.
 *
 * A start reads every slot and takes the newest whole snapshot: the one of the greatest
 * turn, and of equal turns the one that lies last.  Its first save erases the unit behind
 * that snapshot's, going round, and writes the unit's first slot; each later save takes
 * the next slot, and a full unit is left as the newest's was.  So every write goes to a
 * slot that this start erased, and no erase falls on the newest snapshot.
 *
 * Each save waits for its time (store_times.h), and so does the erase before its write.
 *
 * An operation that does not succeed ends saving until the next start, and so does a turn
 * with none behind it.  A start that could not read a slot hands out nothing and writes
 * nothing.  The program sets its values as before.
 *
 * Freestanding, with no static state; all of it is in smlm_store_t, which points into
 * itself and so stays where smlm_store_begin found it.
 */

#ifndef SMLM_STORE_RANGE_H
#define	SMLM_STORE_RANGE_H

#include <stdbool.h>
#include <stdint.h>

#include "range_op.h"
#include "store.h"
#include "store_times.h"

/* A test that runs every order of events takes a range of few units and slots. */
enum {
#ifndef SMLM_TEST_RANGE_UNITS
	SMLM_STORE_UNITS = SMLM_STORE_RANGE_UNITS,
	SMLM_STORE_SLOTS = SMLM_STORE_UNIT_SLOTS,	/* of a unit */
#else
	SMLM_STORE_UNITS = SMLM_TEST_RANGE_UNITS,
	SMLM_STORE_SLOTS = SMLM_TEST_RANGE_SLOTS,
#endif
};

typedef enum smlm_store_state {
	/* The first: a store of zeros, which never began, asks for no operation. */
	SMLM_STORE_ENDED,	/* no change is saved any more in this start */
	SMLM_STORE_READING,	/* the start's read of the range is not over */
	SMLM_STORE_SAVING,	/* the program has its values, and a change owes a save */
	SMLM_STORE_UNREAD,	/* a slot could not be read: nothing is kept in this start */
} smlm_store_state_t;

/*
 * Its members are this module's alone; a caller reads state.
 *
 * The writer stands in unit, whose slots from next on this start has erased.  At a start
 * that is the newest snapshot's unit, or the last of the range without one, with no slot
 * left.  Behind an erase it is the erased unit, and the newest lies in the one before
 * until the first write there has ended.
 */
typedef struct smlm_store {
	smlm_store_slot_t	 slots[2];
	smlm_store_sequence_t	 sequence;	/* all that the board keeps, in one of slots */
	smlm_store_sequence_t	 made;		/* the last one written or being written */
	smlm_store_value_t	*values;
	uint32_t		 count;
	uint32_t		 unit;		/* see next */
	uint32_t		 next;		/* SMLM_STORE_SLOTS: none is left */
	uint32_t		 looked;	/* the slots of the range that are read */
	smlm_store_state_t	 state;
	smlm_range_work_t	 out;		/* the operation that has not ended */
	smlm_store_times_t	 times;
} smlm_store_t;

/*
 * A start with the program's count values, which the store uses until the next one.  No
 * two have one key, and all fit one snapshot at their greatest lengths.  The program runs,
 * and sets values, once state is no more SMLM_STORE_READING.  Without a value there is
 * nothing to read.  The engine's clock has hz ticks a second, and powered time earns a
 * write for each pace_ms milliseconds.
 */
void	smlm_store_begin(smlm_store_t *store, smlm_store_value_t *values,
	    uint32_t count, uint32_t hz, uint32_t pace_ms);

/* The worst that a start has met of its program's values: it turns only to a worse one. */
typedef enum smlm_store_met {
	SMLM_STORE_MET_NO_VALUES,	/* the program keeps none */
	SMLM_STORE_MET_NOTHING,
	SMLM_STORE_MET_WAIT,		/* a save waited for the allowance */
	SMLM_STORE_MET_FAILURE,		/* a save failed, and none follows */
	SMLM_STORE_MET_UNREAD,		/* the start could not read what is kept */
} smlm_store_met_t;

/* Inline, so that the report of a firmware without a store links none of it. */
static inline smlm_store_met_t
smlm_store_met(const smlm_store_t *store)
{
	if (store->count == 0)
		return (SMLM_STORE_MET_NO_VALUES);
	switch (store->state) {
	case SMLM_STORE_UNREAD:
		return (SMLM_STORE_MET_UNREAD);
	case SMLM_STORE_ENDED:
		return (SMLM_STORE_MET_FAILURE);
	case SMLM_STORE_READING:
	case SMLM_STORE_SAVING:
		break;
	}
	return (store->times.waited ? SMLM_STORE_MET_WAIT :
	    SMLM_STORE_MET_NOTHING);
}

/*
 * The next operation, which is then out; SMLM_RANGE_NOTHING while one is, or when nothing
 * is to be done yet.
 */
smlm_range_op_t	smlm_store_next(smlm_store_t *store, uint64_t now);

/*
 * The instant for which smlm_store_next waits, if nothing changes until then, which may
 * be past: 0 for a start's read, SMLM_NEVER while an operation is out or nothing is owed.
 */
uint64_t	smlm_store_wake(const smlm_store_t *store);

/* The operation that is out has ended. */
void	smlm_store_ended(smlm_store_t *store, bool succeeded);

/* Sets value i, below the count of values, also while an operation is out. */
smlm_store_set_t	smlm_store_change(smlm_store_t *store, uint32_t i,
			    const uint8_t *bytes, uint32_t length, uint64_t now);

#endif /* !SMLM_STORE_RANGE_H */
