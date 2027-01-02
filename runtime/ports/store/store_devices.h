/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's entries STORE, one for each kind of value that its programs keep without
 * power, over the store (store_range.h).  The port has one smlm_store_devices_t and carries the store's
 * operations out.  It is some 1,000 bytes, so the entries name a pointer to it, and the port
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

#include <stdbool.h>
#include <stdint.h>

#include "smlm_kind_Store_bytes.h"
#include "smlm_kind_Store_number.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "store_range.h"

/*
 * The most values that one snapshot has room for, which are of one byte each, and the most
 * that are numbers.  An entry has a place more than its kind can use, so that a program
 * with a value too many is told of the room (store_check.h).
 */
enum {
	SMLM_STORE_VALUES = SMLM_STORE_ENTRIES_BYTES / (SMLM_STORE_ENTRY_SIZE + 1),
	SMLM_STORE_NUMBERS = SMLM_STORE_ENTRIES_BYTES /
	    (SMLM_STORE_ENTRY_SIZE + SMLM_STORE_NUMBER_BYTES),
};

/* A caller reads store.state and hands store on; the rest is this module's. */
typedef struct smlm_store_devices {
	smlm_store_t		store;
	smlm_store_value_t	values[SMLM_STORE_VALUES];
	uint32_t		count;		/* of the values */
	uint32_t		hz;
	uint32_t		pace_ms;
	uint64_t		now;		/* when the loop last asked */
} smlm_store_devices_t;

/* Which of all's values a device is. */
typedef struct smlm_store_place {
	smlm_store_devices_t	*all;
	uint32_t		 index;
} smlm_store_place_t;

/* What a number has in the arena. */
typedef struct smlm_store_number {
	smlm_store_place_t	place;
	uint8_t			bytes[SMLM_STORE_NUMBER_BYTES];
} smlm_store_number_t;

/*
 * What a value of bytes has there: as many bytes as its line states for the value, and
 * behind them as many of room, in which a write builds the next one.
 */
typedef struct smlm_store_bytes {
	smlm_store_place_t	place;
	bool			is_lent;	/* the value or the room */
	uint8_t			bytes[];
} smlm_store_bytes_t;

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

extern smlm_kinds_calls_Store_bytes_t	smlm_store_bytes_calls;
extern smlm_kinds_scopes_Store_bytes_t	smlm_store_bytes_scopes;
extern const smlm_range_t	smlm_store_bytes_admits[
    SMLM_KINDS_PARAMETERS_Store_bytes];
extern const uint8_t	smlm_store_bytes_ends[SMLM_KINDS_ENDS_Store_bytes];
smlm_device_configure_t	smlm_store_bytes_configure;
smlm_device_reset_t	smlm_store_bytes_reset;

/*
 * The entries' rows in a board's table, where all is the address of the port's pointer.
 * They have one unit, with the check of store_check.h.
 */
#define	SMLM_STORE_NUMBER_ENTRY(all, of_unit) {				\
	.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Store_number],	\
	.calls = smlm_store_number_calls,				\
	.reset = smlm_store_number_reset,				\
	.configure = smlm_store_number_configure, .state = (all),	\
	.name = "STORE", .admits = smlm_store_number_admits,		\
	.ends = smlm_store_number_ends,					\
	.end_count = SMLM_KINDS_ENDS_Store_number, .unit = (of_unit),	\
	.places = SMLM_STORE_NUMBERS + 1,				\
	.storage = { .fixed = sizeof(smlm_store_number_t) } }

#define	SMLM_STORE_BYTES_ENTRY(all, of_unit) {				\
	.kind = &smlm_kinds_table[SMLM_KINDS_KIND_Store_bytes],		\
	.calls = smlm_store_bytes_calls,				\
	.scopes = smlm_store_bytes_scopes,				\
	.reset = smlm_store_bytes_reset,				\
	.configure = smlm_store_bytes_configure, .state = (all),	\
	.name = "STORE", .admits = smlm_store_bytes_admits,		\
	.ends = smlm_store_bytes_ends,					\
	.end_count = SMLM_KINDS_ENDS_Store_bytes, .unit = (of_unit),	\
	.places = SMLM_STORE_VALUES + 1,				\
	.storage = { .fixed = sizeof(smlm_store_bytes_t), .each = 2,	\
	    .counted = SMLM_KINDS_PARAMETER_Store_bytes_bytes } }

#endif /* !SMLM_STORE_DEVICES_H */
