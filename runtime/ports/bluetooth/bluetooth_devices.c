/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The kinds of device that are Bluetooth's: bluetooth_devices.h. */

#include "bluetooth_devices.h"
#include "smlm_kinds.h"

#define	CHARACTERISTIC(name)	SMLM_KINDS_PARAMETER_Bluetooth_characteristic_##name

#define	WHOLE(kind, name)						\
	[SMLM_KINDS_PARAMETER_##kind##_##name] = {			\
	    SMLM_KINDS_LEAST_##kind##_##name,				\
	    SMLM_KINDS_GREATEST_##kind##_##name }

const smlm_range_t smlm_characteristic_admits[] = {
	WHOLE(Bluetooth_characteristic, bytes),
	WHOLE(Bluetooth_characteristic, description),
	WHOLE(Bluetooth_characteristic, first),
	WHOLE(Bluetooth_characteristic, identifier),
	WHOLE(Bluetooth_characteristic, notify),
	WHOLE(Bluetooth_characteristic, place),
	WHOLE(Bluetooth_characteristic, read),
	WHOLE(Bluetooth_characteristic, service),
	WHOLE(Bluetooth_characteristic, write)
};

const smlm_range_t smlm_advertisement_admits[] = {
	WHOLE(Bluetooth_advertisement, bytes),
	WHOLE(Bluetooth_advertisement, key),
	WHOLE(Bluetooth_advertisement, listed),
	WHOLE(Bluetooth_advertisement, name)
};

const uint8_t smlm_characteristic_ends[] = {
	SMLM_KINDS_END_Bluetooth_characteristic_reset
};
const uint8_t smlm_advertisement_ends[] = {
	SMLM_KINDS_END_Bluetooth_advertisement_withdraw
};

/* No operation of either kind has an argument. */

static uint64_t
count(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_characteristic_count(state));
}

static uint64_t
open_read(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_characteristic_lend_value(state, lent) ? 0 :
	    SMLM_KINDS_ERROR_Bluetooth_characteristic_read_Empty);
}

static uint64_t
open_write(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_characteristic_lend_room(state, lent) ? 0 :
	    SMLM_KINDS_ERROR_Bluetooth_characteristic_write_Busy);
}

static uint64_t
open_advertise(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_advertisement_lend_room(state, lent) ? 0 :
	    SMLM_KINDS_ERROR_Bluetooth_advertisement_advertise_Busy);
}

smlm_kinds_calls_Bluetooth_characteristic_t smlm_characteristic_calls = {
	[SMLM_KINDS_OPERATION_Bluetooth_characteristic_count] = count
};

smlm_kinds_scopes_Bluetooth_characteristic_t smlm_characteristic_scopes = {
	[SMLM_KINDS_OPERATION_Bluetooth_characteristic_read] = {
		.open = open_read, .close = smlm_characteristic_returned },
	[SMLM_KINDS_OPERATION_Bluetooth_characteristic_write] = {
		.open = open_write, .close = smlm_characteristic_replace,
		.discard = smlm_characteristic_discard }
};

/* The one operation lends. */
smlm_kinds_calls_Bluetooth_advertisement_t smlm_advertisement_calls = {
	[SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise] = NULL
};

smlm_kinds_scopes_Bluetooth_advertisement_t smlm_advertisement_scopes = {
	[SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise] = {
		.open = open_advertise, .close = smlm_advertisement_accept,
		.discard = smlm_advertisement_discard }
};

static_assert(SMLM_KINDS_GREATEST_Bluetooth_characteristic_bytes <=
    SMLM_BLUETOOTH_VALUE_BYTES &&
    SMLM_KINDS_GREATEST_Bluetooth_characteristic_first <=
    SMLM_BLUETOOTH_VALUE_BYTES &&
    SMLM_KINDS_GREATEST_Bluetooth_advertisement_bytes <=
    SMLM_BLUETOOTH_DATA_BYTES);

/* The strings stand one behind the other, in the order of their parameters. */
static const uint8_t *
first_value(const int64_t parameters[], const uint8_t strings[])
{
	const smlm_kind_t *kind =
	    &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_characteristic];

	for (uint32_t i = 0; i < CHARACTERISTIC(first); i++)
		if (kind->parameters[i].sort == SMLM_SORT_STRING)
			strings += parameters[i];
	return (strings);
}

void
smlm_characteristic_configure(smlm_characteristic_t *c, smlm_ready_t *ready,
    const int64_t parameters[], const uint8_t strings[])
{
	*c = (smlm_characteristic_t){
		.most = (uint32_t)parameters[CHARACTERISTIC(bytes)],
		.phone_reads = parameters[CHARACTERISTIC(read)] != 0,
		.phone_writes = parameters[CHARACTERISTIC(write)] != 0,
		.phone_listens = parameters[CHARACTERISTIC(notify)] != 0,
		.ready = ready,
		.first.length = (uint32_t)parameters[CHARACTERISTIC(first)],
	};
	__builtin_memcpy(c->first.bytes,
	    first_value(parameters, strings), c->first.length);
	smlm_characteristic_reset(c, smlm_characteristic_ends[0]);
}
