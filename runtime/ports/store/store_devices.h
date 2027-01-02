/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's entry STORE: the values that its programs keep without power, over the store
 * (store_range.h).  The port has one smlm_store_devices_t and carries the store's
 * operations out.  It is some 1,000 bytes, so the entry names a pointer to it, and the port
 * may choose its place at a start, outside the arena.  Of every start, in this order:
 *
 *	smlm_store_devices_open(), before smlm_start(), which then states the program's
 *	values, one for each that an app holds;
 *
 *	smlm_store_devices_next() and smlm_store_ended(), until the store's state is no more
 *	SMLM_STORE_READING: now each value is what was kept.  Without a value that is at
 *	once, and nothing is read;
 *
 *	and then, in front of every run of the engine, smlm_store_devices_next() with the
 *	time.  A value that the run sets is changed at that time.  The loop sleeps no longer
 *	than until smlm_store_wake().
 *
 * A value's bytes lie in the engine's arena.  So behind the arena's end, and behind
 * smlm_reset_devices(), which a port may take for it, no operation is asked for.
 */

#ifndef SMLM_STORE_DEVICES_H
#define	SMLM_STORE_DEVICES_H

#include <stdint.h>

#include "smlm_kind_Store_number.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "store_range.h"

/*
 * The numbers that one snapshot has room for, and the places of the entry: one more, so
 * that a program with a number too many is told of the room (store_check.h).
 */
enum {
	SMLM_STORE_NUMBERS = SMLM_STORE_ENTRIES_BYTES /
	    (SMLM_STORE_ENTRY_SIZE + SMLM_STORE_NUMBER_BYTES),
	SMLM_STORE_PLACES = SMLM_STORE_NUMBERS + 1,
};

/* A caller reads store.state and hands store on; the rest is this module's. */
typedef struct smlm_store_devices {
	smlm_store_t		store;
	smlm_store_value_t	values[SMLM_STORE_PLACES];
	uint32_t		count;		/* of the values */
	uint32_t		hz;
	uint32_t		pace_ms;
	uint64_t		now;		/* when the loop last asked */
} smlm_store_devices_t;

/* What a number has in the arena. */
typedef struct smlm_store_number {
	smlm_store_devices_t	*all;
	uint32_t		 index;		/* among all's values */
	uint8_t			 bytes[SMLM_STORE_NUMBER_BYTES];
} smlm_store_number_t;

/* A start: no value yet; the clock and the pace are smlm_store_begin's. */
void	smlm_store_devices_open(smlm_store_devices_t *all, uint32_t hz,
	    uint32_t pace_ms);

/* smlm_store_next(), whose time is that of what the program sets from now on. */
smlm_range_op_t	smlm_store_devices_next(smlm_store_devices_t *all, uint64_t now);

/* That time alone, for a loop that asks for the store's operations elsewhere (range_turn.h). */
void	smlm_store_devices_at(smlm_store_devices_t *all, uint64_t now);

extern smlm_kinds_calls_Store_number_t	smlm_store_number_calls;
extern const smlm_range_t	smlm_store_number_admits[
    SMLM_KINDS_PARAMETERS_Store_number];
extern const uint8_t	smlm_store_number_ends[SMLM_KINDS_ENDS_Store_number];
smlm_device_configure_t	smlm_store_number_configure;
smlm_device_reset_t	smlm_store_number_reset;

/*
 * The entry's row in a board's table, where all is the address of the port's pointer; its
 * unit has the check of store_check.h.
 */
#define	SMLM_STORE_NUMBER_ENTRY(all, of_unit) {				\
	.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Store_number],	\
	.calls = smlm_store_number_calls,				\
	.reset = smlm_store_number_reset,				\
	.configure = smlm_store_number_configure, .state = (all),	\
	.name = "STORE", .admits = smlm_store_number_admits,		\
	.ends = smlm_store_number_ends,					\
	.end_count = SMLM_KINDS_ENDS_Store_number, .unit = (of_unit),	\
	.places = SMLM_STORE_PLACES,					\
	.storage = { .fixed = sizeof(smlm_store_number_t) } }

#endif /* !SMLM_STORE_DEVICES_H */
