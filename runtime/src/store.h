/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The values kept without power: one snapshot of all that is kept, and the values of the
 * program that runs.
 *
 * A snapshot is a slot's bytes: a head with a turn, and the sequence of entries, each a
 * key, a kind and the bytes of a value.  The bytes come from a memory or a file and are
 * untrusted: whatever they are, each function here reads within the slot and ends after
 * at most as many entries as a slot has room for.
 *
 * Freestanding, with no static state and no effect but on what it is handed.
 */

#ifndef SMLM_STORE_H
#define	SMLM_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_store.h"

typedef struct smlm_store_slot {
	uint8_t	bytes[SMLM_STORE_SLOT_BYTES];
} smlm_store_slot_t;

/*
 * The entries of a whole snapshot, where they lie, and its turn.  Nothing kept is no slot,
 * no bytes and turn 0.  smlm_store_read and smlm_store_make alone make one of a slot,
 * which stays unchanged for as long as the sequence is used.
 */
typedef struct smlm_store_sequence {
	const smlm_store_slot_t	*slot;
	uint32_t		 used;	/* the bytes of all entries */
	uint32_t		 turn;
} smlm_store_sequence_t;

/*
 * A value of the program: what its line states, and what it is now.  The caller fills in
 * all of it, the first value too, and lends bytes, with room for most.
 */
typedef struct smlm_store_value {
	uint64_t		 key;
	uint8_t			*bytes;
	smlm_store_value_kind_t	 kind;
	uint8_t			 most;		/* a number's is SMLM_STORE_NUMBER_BYTES */
	uint8_t			 length;	/* of what it is now */
	bool			 kept;		/* a save writes it */
} smlm_store_value_t;

typedef enum smlm_store_set {
	SMLM_STORE_SET_REFUSED,	/* the value's line does not admit the length */
	SMLM_STORE_SET_SAME,	/* it was kept and is what it was */
	SMLM_STORE_SET_CHANGED,	/* a save is owed */
} smlm_store_set_t;

/*
 * Whether slot is a whole snapshot: its bytes pass the check, it states this format, and
 * every length lies within it.  Fills *sequence if so, and leaves it alone if not.
 */
bool	smlm_store_read(const smlm_store_slot_t *slot,
	    smlm_store_sequence_t *sequence);

/*
 * Hands value what is kept under its key: the first entry of that key, if the kind is the
 * value's and its line admits the length.  Otherwise value stays as it is.
 */
void	smlm_store_hand(const smlm_store_sequence_t *sequence,
	    smlm_store_value_t *value);

/* Makes value the length bytes at bytes, which may be none, and keeps it from now on. */
smlm_store_set_t	smlm_store_set(smlm_store_value_t *value,
			    const uint8_t *bytes, uint32_t length);

/*
 * Makes the snapshot of a save in slot, which is not the one that before lies in: the
 * values that are kept, in their order; behind them the entries of before, in theirs,
 * without those whose keys stand in front; up to the first that has no room.  Gives the
 * new sequence.
 */
smlm_store_sequence_t	smlm_store_make(smlm_store_slot_t *slot,
			    const smlm_store_sequence_t *before,
			    const smlm_store_value_t *values, uint32_t count,
			    uint32_t turn);

#endif /* !SMLM_STORE_H */
