/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board of one kept number in logical time: the store, its memory and the loop that
 * carries out what the store names.  The clock has a tick for each millisecond and goes on
 * from event to event; an operation takes no time.
 */

#ifndef STORE_BOARD_H
#define	STORE_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "range_memory.h"
#include "store_range.h"

enum {
	STORE_BOARD_HZ = 1000,
	STORE_BOARD_PACE = SMLM_STORE_RP2040_PACE_MS,
};

/* The operations that were carried out, by their work, refused ones among them. */
typedef struct store_counts {
	uint32_t	reads, erases, writes;
} store_counts_t;

typedef struct store_board {
	range_memory_t		memory;
	smlm_store_t		store;
	smlm_store_value_t	value;
	uint8_t			bytes[SMLM_STORE_NUMBER_BYTES];
	uint64_t		now;
	uint64_t		written_at;	/* when the last write began */
	store_counts_t		counts;		/* since the test last made them 0 */
	smlm_range_work_t	refuses;	/* what the memory refuses, or nothing */
	bool			reads_erased;	/* a unit does, whose erase was refused */
} store_board_t;

/* An erased board without power, for free; the process ends without the memory. */
store_board_t	*store_board_new(void);

/* A start at clock 0, whose program has values values, 0 or 1, of first value 0. */
void	store_board_start(store_board_t *board, uint32_t values);

void	store_board_set(store_board_t *board, uint32_t number);
uint32_t	store_board_number(const store_board_t *board);

/* Carries out one operation that is due; false where none is. */
bool	store_board_step(store_board_t *board);

/* Goes on to the instant end, and carries out what is due until then. */
void	store_board_run(store_board_t *board, uint64_t end);

/* Goes on until the store waits for nothing. */
void	store_board_settle(store_board_t *board);

#endif /* !STORE_BOARD_H */
