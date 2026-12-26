/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio driver of the Zephyr port: bluetooth.h. */

#include <stdatomic.h>

#include "bluetooth.h"
#include "smlm_zephyr.h"

#define	ADVERTISEMENT(name)	SMLM_KINDS_PARAMETER_Bluetooth_advertisement_##name

/*
 * What the bindings state.  The engine's thread writes it before the driver's
 * thread starts, which then adds the default name and is the only one to read it,
 * but for the most bytes of the data.
 */
static struct {
	smlm_advertisement_lines_t lines;
	bool		bound;		/* some device of the radio's */
	uint8_t		name[SMLM_BLUETOOTH_NAME_BYTES];
	uint8_t		listed[SMLM_BLUETOOTH_LIST_BYTES];
	uint8_t		key[SMLM_BLUETOOTH_IDENTIFIER_BYTES];
	const uint8_t	*services[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES];
} stated = {
	.lines = {
		.name = stated.name,
		.listed = stated.listed,
		.key = stated.key,
		.services = stated.services,
	},
};

static atomic_bool started;

/* ---- the advertisement's device ---- */

smlm_advertisement_t smlm_bluetooth_advertisement;

#define	WHOLE(name)							\
	[ADVERTISEMENT(name)] = {					\
	    SMLM_KINDS_LEAST_Bluetooth_advertisement_##name,		\
	    SMLM_KINDS_GREATEST_Bluetooth_advertisement_##name }

const smlm_range_t smlm_bluetooth_advertisement_admits[
    SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] = {
	WHOLE(bytes), WHOLE(key), WHOLE(listed), WHOLE(name),
};

const uint8_t smlm_bluetooth_advertisement_ends[
    SMLM_KINDS_ENDS_Bluetooth_advertisement] = {
	SMLM_KINDS_END_Bluetooth_advertisement_withdraw,
};

static uint64_t
advertise_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_advertisement_lend_room(state, lent) ? 0 :
	    SMLM_KINDS_ERROR_Bluetooth_advertisement_advertise_Busy);
}

/* The kind has no call: its one operation lends. */
smlm_kinds_calls_Bluetooth_advertisement_t smlm_bluetooth_advertisement_calls = {
	[SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise] = NULL,
};

smlm_kinds_scopes_Bluetooth_advertisement_t
    smlm_bluetooth_advertisement_scopes = {
	[SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise] = {
		.open = advertise_open,
		.close = smlm_advertisement_accept,
		.discard = smlm_advertisement_discard,
	},
};

/* Copies the first string of a row and answers where the next one begins. */
static const uint8_t *
copy_string(uint8_t *to, const uint8_t *strings, uint32_t bytes)
{
	__builtin_memcpy(to, strings, bytes);
	return (strings + bytes);
}

/* The strings stand in the order of their parameters. */
static_assert(ADVERTISEMENT(key) < ADVERTISEMENT(listed) &&
    ADVERTISEMENT(listed) < ADVERTISEMENT(name));

/* The storage holds the most that the kind has of each. */
#define	MOST(name)	SMLM_KINDS_GREATEST_Bluetooth_advertisement_##name
static_assert(MOST(key) <= sizeof(stated.key) &&
    MOST(listed) <= sizeof(stated.listed) &&
    MOST(name) <= sizeof(stated.name) &&
    MOST(bytes) <= SMLM_BLUETOOTH_DATA_BYTES);

void
smlm_bluetooth_advertisement_configure(void *state, const int64_t parameters[],
    const uint8_t strings[], uint32_t end)
{
	smlm_advertisement_lines_t *lines = &stated.lines;

	(void)state;
	(void)end;
	lines->data_bytes = (uint32_t)parameters[ADVERTISEMENT(bytes)];
	lines->key_bytes = (uint32_t)parameters[ADVERTISEMENT(key)];
	lines->listed_bytes = (uint32_t)parameters[ADVERTISEMENT(listed)];
	lines->name_bytes = (uint32_t)parameters[ADVERTISEMENT(name)];
	strings = copy_string(stated.key, strings, lines->key_bytes);
	strings = copy_string(stated.listed, strings, lines->listed_bytes);
	copy_string(stated.name, strings, lines->name_bytes);
	stated.bound = true;
}

void
smlm_bluetooth_serves(const uint8_t *service)
{
	stated.services[stated.lines.service_count++] = service;
	stated.bound = true;
}

void
smlm_bluetooth_start(void)
{
	if (!stated.bound)
		return;
	smlm_advertisement_begin(&smlm_bluetooth_advertisement, &stated.lines);
	smlm_zephyr_bluetooth_start();
}

bool
smlm_bluetooth_started(void)
{
	return (atomic_load_explicit(&started, memory_order_acquire));
}

bool
smlm_bluetooth_outstanding(void)
{
	return (stated.bound &&
	    smlm_advertisement_outstanding(&smlm_bluetooth_advertisement));
}

/* ---- the driver's thread ---- */

/* The name of a board whose bindings state none: its address tells it apart. */
static void
make_default_name(const uint8_t address_end[2])
{
	static const char digits[] = "0123456789ABCDEF";
	static const char start[] = SMLM_BLUETOOTH_DEFAULT_NAME_START;
	uint32_t at = sizeof(start) - 1;

	static_assert(sizeof(start) - 1 + 4 <= sizeof(stated.name));
	__builtin_memcpy(stated.name, start, at);
	for (uint32_t i = 0; i < 2; i++) {
		stated.name[at++] = (uint8_t)digits[address_end[i] >> 4];
		stated.name[at++] = (uint8_t)digits[address_end[i] & 0xF];
	}
	stated.lines.name_bytes = at;
}

/*
 * Has Zephyr take both packets, and answers whether it did.  Only lines that no
 * check admitted make one that does not fit, which has no whole fields.
 */
static bool
hand_over(const smlm_advertisement_packets_t *packets)
{
	const smlm_zephyr_advertising_t update = {
		.advertisement = packets->advertisement.bytes,
		.scan_answer = packets->scan_answer.bytes,
		.advertisement_bytes = packets->advertisement.count,
		.scan_answer_bytes = packets->scan_answer.count,
		.interval_least = SMLM_BLUETOOTH_INTERVAL_LEAST,
		.interval_most = SMLM_BLUETOOTH_INTERVAL_MOST,
		.connectable = stated.lines.service_count > 0,
	};

	return (update.advertisement_bytes <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    update.scan_answer_bytes <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    smlm_zephyr_bluetooth_advertise(&update));
}

void
smlm_zephyr_bluetooth_main(void)
{
	const smlm_advertisement_packets_t *packets;
	uint8_t address_end[2];
	uint64_t again;

	if (!smlm_zephyr_bluetooth_enable(address_end))
		return;
	if (stated.lines.name_bytes == 0)
		make_default_name(address_end);
	atomic_store_explicit(&started, true, memory_order_release);
	for (;;) {
		packets = smlm_advertisement_take(&smlm_bluetooth_advertisement,
		    smlm_zephyr_uptime_ms(), &again);
		if (packets != NULL) {
			bool taken = hand_over(packets);

			smlm_advertisement_ended(&smlm_bluetooth_advertisement,
			    taken, smlm_zephyr_uptime_ms());
			continue;
		}
#ifdef SMLM_ZEPHYR_SEED_WAITS_FOR_ENGINE
		/* Seeded fault: a refused update waits for the program's next. */
		again = SMLM_NEVER;
#endif
		smlm_zephyr_bluetooth_wait(again);
	}
}
