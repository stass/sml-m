/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A board's entry STORE: store_devices.h. */

#include "store_devices.h"

const smlm_range_t smlm_store_number_admits[] = {
	[SMLM_KINDS_PARAMETER_Store_number_first] = {
	    SMLM_KINDS_LEAST_Store_number_first,
	    SMLM_KINDS_GREATEST_Store_number_first },
	[SMLM_KINDS_PARAMETER_Store_number_key] = {
	    SMLM_KINDS_LEAST_Store_number_key,
	    SMLM_KINDS_GREATEST_Store_number_key },
};

const uint8_t smlm_store_number_ends[] = { SMLM_KINDS_END_Store_number_keep };

static void
put_number(uint8_t bytes[static SMLM_STORE_NUMBER_BYTES], uint32_t number)
{
	for (uint32_t i = 0; i < SMLM_STORE_NUMBER_BYTES; i++)
		bytes[i] = (uint8_t)(number >> (8 * i));
}

static uint64_t
number_of(const uint8_t *bytes, uint32_t count)
{
	uint64_t number = 0;

	for (uint32_t i = 0; i < count; i++)
		number |= (uint64_t)bytes[i] << (8 * i);
	return (number);
}

void
smlm_store_devices_open(smlm_store_devices_t *all, uint32_t hz,
    uint32_t pace_ms)
{
	all->count = 0;
	all->hz = hz;
	all->pace_ms = pace_ms;
	all->now = 0;
	smlm_store_begin(&all->store, all->values, 0, hz, pace_ms);
}

void
smlm_store_devices_at(smlm_store_devices_t *all, uint64_t now)
{
	all->now = now;
}

smlm_range_op_t
smlm_store_devices_next(smlm_store_devices_t *all, uint64_t now)
{
	smlm_store_devices_at(all, now);
	return (smlm_store_next(&all->store, now));
}

/*
 * The store begins anew with each value that a start states, and has all of them before
 * the loop asks for the first operation.
 */
void
smlm_store_number_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_store_devices_t *all = *(smlm_store_devices_t **)state;
	smlm_store_number_t *number = storage;

	(void)ready;
	(void)end;
	/*
	 * No room, or more values than an engine binds: the port opened nothing before
	 * this start.
	 */
	if (all == NULL || all->count == SMLM_STORE_PLACES)
		__builtin_trap();
	*number = (smlm_store_number_t){ .all = all, .index = all->count };
	put_number(number->bytes,
	    (uint32_t)parameters[SMLM_KINDS_PARAMETER_Store_number_first]);
	/* The key is the one string of the kind. */
	all->values[all->count++] = (smlm_store_value_t){
		.key = number_of(strings, SMLM_STORE_KEY_BYTES),
		.bytes = number->bytes,
		.kind = SMLM_STORE_VALUE_KIND_NUMBER,
		.most = SMLM_STORE_NUMBER_BYTES,
		.length = SMLM_STORE_NUMBER_BYTES,
	};
	smlm_store_begin(&all->store, all->values, all->count, all->hz,
	    all->pace_ms);
}

/* The one end policy keeps the value as it is. */
void
smlm_store_number_reset(void *state, uint32_t end)
{
	(void)state;
	(void)end;
}

static uint64_t
get(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	const smlm_store_number_t *number = state;

	(void)first;
	(void)second;
	(void)third;
	return (number_of(number->bytes, SMLM_STORE_NUMBER_BYTES));
}

static uint64_t
set(void *state, uint32_t to, uint32_t second, uint32_t third)
{
	const smlm_store_number_t *number = state;
	uint8_t bytes[SMLM_STORE_NUMBER_BYTES];

	(void)second;
	(void)third;
	put_number(bytes, to);
	(void)smlm_store_change(&number->all->store, number->index, bytes,
	    sizeof(bytes), number->all->now);
	return (0);
}

smlm_kinds_calls_Store_number_t smlm_store_number_calls = {
	[SMLM_KINDS_OPERATION_Store_number_get] = get,
	[SMLM_KINDS_OPERATION_Store_number_set] = set
};
