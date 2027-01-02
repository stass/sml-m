/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A board's entries STORE: store_devices.h. */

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

const smlm_range_t smlm_store_bytes_admits[] = {
	[SMLM_KINDS_PARAMETER_Store_bytes_bytes] = {
	    SMLM_KINDS_LEAST_Store_bytes_bytes,
	    SMLM_KINDS_GREATEST_Store_bytes_bytes },
	[SMLM_KINDS_PARAMETER_Store_bytes_key] = {
	    SMLM_KINDS_LEAST_Store_bytes_key,
	    SMLM_KINDS_GREATEST_Store_bytes_key },
};

const uint8_t smlm_store_bytes_ends[] = { SMLM_KINDS_END_Store_bytes_keep };

static_assert(SMLM_KINDS_GREATEST_Store_bytes_bytes ==
    SMLM_STORE_GREATEST_BYTES);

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
 * The place of a value that a start states.  The store begins anew with each, and has all
 * of them before the loop asks for the first operation.  The key is the one string of
 * each kind.
 */
static smlm_store_place_t
place_of(void *state, const uint8_t strings[], const smlm_store_value_t *value)
{
	smlm_store_devices_t *all = *(smlm_store_devices_t **)state;

	/*
	 * No room, or more values than the unit's check admits: the port opened nothing
	 * before this start.
	 */
	if (all == NULL || all->count == SMLM_STORE_VALUES)
		__builtin_trap();
	all->values[all->count] = *value;
	all->values[all->count].key = number_of(strings, SMLM_STORE_KEY_BYTES);
	all->count++;
	smlm_store_begin(&all->store, all->values, all->count, all->hz,
	    all->pace_ms);
	return ((smlm_store_place_t){ .all = all, .index = all->count - 1 });
}

static void
change(const smlm_store_place_t *place, const uint8_t *bytes, uint32_t count)
{
	(void)smlm_store_change(&place->all->store, place->index, bytes, count,
	    place->all->now);
}

/* ---- a number ---- */

void
smlm_store_number_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_store_number_t *number = storage;

	(void)ready;
	(void)end;
	put_number(number->bytes,
	    (uint32_t)parameters[SMLM_KINDS_PARAMETER_Store_number_first]);
	number->place = place_of(state, strings, &(smlm_store_value_t){
	    .bytes = number->bytes, .kind = SMLM_STORE_VALUE_KIND_NUMBER,
	    .most = SMLM_STORE_NUMBER_BYTES, .length = SMLM_STORE_NUMBER_BYTES });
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
	change(&number->place, bytes, sizeof(bytes));
	return (0);
}

smlm_kinds_calls_Store_number_t smlm_store_number_calls = {
	[SMLM_KINDS_OPERATION_Store_number_get] = get,
	[SMLM_KINDS_OPERATION_Store_number_set] = set
};

/* ---- bytes ---- */

static const smlm_store_value_t *
value_of(const smlm_store_bytes_t *device)
{
	return (&device->place.all->values[device->place.index]);
}

void
smlm_store_bytes_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_store_bytes_t *device = storage;

	(void)ready;
	(void)end;
	device->is_lent = false;
	device->place = place_of(state, strings, &(smlm_store_value_t){
	    .bytes = device->bytes, .kind = SMLM_STORE_VALUE_KIND_BYTES,
	    .most = (uint8_t)parameters[SMLM_KINDS_PARAMETER_Store_bytes_bytes] });
}

/* The one end policy keeps the value.  What was lent is the device's again. */
void
smlm_store_bytes_reset(void *state, uint32_t end)
{
	smlm_store_bytes_t *device = state;

	(void)end;
	device->is_lent = false;
}

static uint64_t
open_read(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	smlm_store_bytes_t *device = state;

	(void)first;
	(void)second;
	(void)third;
	if (device->is_lent)
		return (SMLM_KINDS_ERROR_Store_bytes_read_Empty);
	device->is_lent = true;
	*lent = (smlm_lent_t){ .bytes = device->bytes,
	    .length = value_of(device)->length };
	return (0);
}

static void
close_read(void *state, uint32_t count)
{
	smlm_store_bytes_t *device = state;

	(void)count;
	device->is_lent = false;
}

/* Where a write puts its bytes until it ends: behind the value. */
static uint8_t *
written_to(smlm_store_bytes_t *device)
{
#ifdef SMLM_STORE_DEVICES_SEED_IN_PLACE
	/* Seeded fault: a write that its holder does not end leaves a part of a value. */
	return (device->bytes);
#else
	return (&device->bytes[value_of(device)->most]);
#endif
}

static uint64_t
open_write(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	smlm_store_bytes_t *device = state;
	const uint32_t most = value_of(device)->most;

	(void)first;
	(void)second;
	(void)third;
	if (device->is_lent)
		return (SMLM_KINDS_ERROR_Store_bytes_write_Busy);
	device->is_lent = true;
	*lent = (smlm_lent_t){ .room = written_to(device), .length = most };
	return (0);
}

static void
close_write(void *state, uint32_t count)
{
	smlm_store_bytes_t *device = state;

	change(&device->place, written_to(device), count);
	device->is_lent = false;
}

static void
discard_write(void *state)
{
	smlm_store_bytes_t *device = state;

#ifdef SMLM_STORE_DEVICES_SEED_FIRST_BYTES
	/* Seeded fault: a value too long is kept as far as it has room. */
	close_write(state, value_of(device)->most);
#endif
	device->is_lent = false;
}

/* Both operations lend. */
smlm_kinds_calls_Store_bytes_t smlm_store_bytes_calls = {
	[SMLM_KINDS_OPERATION_Store_bytes_read] = NULL,
	[SMLM_KINDS_OPERATION_Store_bytes_write] = NULL
};

smlm_kinds_scopes_Store_bytes_t smlm_store_bytes_scopes = {
	[SMLM_KINDS_OPERATION_Store_bytes_read] = {
		.open = open_read, .close = close_read },
	[SMLM_KINDS_OPERATION_Store_bytes_write] = {
		.open = open_write, .close = close_write,
		.discard = discard_write }
};
