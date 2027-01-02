/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board's own check of its radio: check.h.
 *
 * Each binding is read once, at the start.  A rule is then a question about one
 * binding of the app that is judged, which may look at all of them.
 */

#include <stdbool.h>
#include <stdint.h>

#include "check.h"
#include "identifier.h"
#include "packets.h"
#include "smlm_bluetooth.h"
#ifdef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT
#include "console_identifier.h"
#endif
#include "smlm_kind_Bluetooth_advertisement.h"
#include "smlm_kind_Bluetooth_characteristic.h"
#include "smlm_kinds.h"
#include "utf8.h"

/* The number of a parameter of each kind. */
#define	OF_CHARACTERISTIC(name)						\
	SMLM_KINDS_PARAMETER_Bluetooth_characteristic_##name
#define	OF_ADVERTISEMENT(name)						\
	SMLM_KINDS_PARAMETER_Bluetooth_advertisement_##name

enum { MOST = SMLM_BLUETOOTH_CHARACTERISTIC_PLACES +
    SMLM_BLUETOOTH_ADVERTISEMENT_PLACES };
static_assert(SMLM_BLUETOOTH_CHECK_RULE_COUNT < SMLM_BLUETOOTH_CHECK_TABLE);

/*
 * What a load admits of a parameter, on which each read below relies: whole
 * identifiers, and no more data than a packet's calculation has room for.
 */
#define	LEAST(name)	SMLM_KINDS_LEAST_Bluetooth_##name
#define	GREATEST(name)	SMLM_KINDS_GREATEST_Bluetooth_##name
static_assert(LEAST(characteristic_service) ==
    SMLM_BLUETOOTH_IDENTIFIER_BYTES);
static_assert(LEAST(characteristic_identifier) ==
    SMLM_BLUETOOTH_IDENTIFIER_BYTES);
static_assert(LEAST(advertisement_bytes) == 0 &&
    GREATEST(advertisement_bytes) <= SMLM_BLUETOOTH_DATA_BYTES);

/* The bindings of the radio, of every app. */
typedef struct {
	smlm_unit_binding_t	at[MOST];
	uint32_t		count;
} radio_t;

/* A string of bytes. */
typedef struct {
	const uint8_t	*bytes;
	uint32_t	 count;
} string_t;

/* The strings of a binding lie one behind another in the parameters' order. */
static string_t
string_of(const smlm_unit_binding_t *b, uint32_t parameter)
{
	const smlm_parameter_t *kinds = b->entry->kind->parameters;
	const uint8_t *bytes = b->strings;

	for (uint32_t i = 0; i < parameter; i++) {
		if (kinds[i].sort == SMLM_SORT_STRING)
			bytes += b->parameters[i];
	}
	return ((string_t){ .bytes = bytes,
	    .count = (uint32_t)b->parameters[parameter] });
}

static bool
is_characteristic(const smlm_unit_binding_t *b)
{
	return (b->entry->kind ==
	    &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_characteristic]);
}

static bool
is_advertisement(const smlm_unit_binding_t *b)
{
	return (b->entry->kind ==
	    &smlm_kinds_table[SMLM_KINDS_KIND_Bluetooth_advertisement]);
}

static bool
is_same(const uint8_t *a, const uint8_t *b)
{
	return (__builtin_memcmp(a, b, SMLM_BLUETOOTH_IDENTIFIER_BYTES) == 0);
}

/* Whether b is a characteristic of the service. */
static bool
is_of(const smlm_unit_binding_t *b, const uint8_t *service)
{
	return (is_characteristic(b) &&
	    is_same(string_of(b, OF_CHARACTERISTIC(service)).bytes, service));
}

/* Whether the table has the service. */
static bool
is_stated(const radio_t *radio, const uint8_t *service)
{
	for (uint32_t i = 0; i < radio->count; i++) {
		if (is_of(&radio->at[i], service))
			return (true);
	}
	return (false);
}

/*
 * Whether the service has a characteristic of another app than app, and any of
 * its characteristics was bound by a request.
 */
static bool
is_shared_by_request(const radio_t *radio, const uint8_t *service, uint32_t app)
{
	bool of_another = false, requested = false;

	for (uint32_t i = 0; i < radio->count; i++) {
		const smlm_unit_binding_t *b = &radio->at[i];

		if (!is_of(b, service))
			continue;
		of_another = of_another || b->app != app;
		requested = requested || b->policy == 0;
	}
	return (of_another && requested);
}

typedef enum { SERVICE, CHARACTERISTIC } place_t;

#ifdef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT
/* Whether it is one of the board's console's, of that place. */
static bool
is_of_console(const uint8_t *identifier, place_t place)
{
	uint8_t bytes[SMLM_BLUETOOTH_IDENTIFIER_BYTES];

	for (uint32_t i = 1; i <= SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT; i++) {
		if ((i == SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_SERVICE) !=
		    (place == SERVICE))
			continue;
		smlm_bluetooth_console_identifier(
		    (smlm_bluetooth_console_identifier_t)i, bytes);
		if (is_same(identifier, bytes))
			return (true);
	}
	return (false);
}
#endif

/* Whether it is the one of messages between boards, which is a service's. */
static bool
is_of_messages(const uint8_t *identifier)
{
	for (uint32_t i = 0; i < SMLM_BLUETOOTH_IDENTIFIER_BYTES; i++) {
		if (identifier[i] !=
		    smlm_bluetooth_identifier_byte(SMLM_BLUETOOTH_MESSAGE_IDENTIFIER, i))
			return (false);
	}
#ifndef SMLM_BLUETOOTH_CHECK_SEED_SPEAKS_AS_BOARD
	return (true);
#else
	/* Seeded fault: a program can advertise as a board that sends. */
	return (false);
#endif
}

/*
 * Whether the firmware keeps the identifier from the place: one of the table's
 * own grammar, of what the board's own two services have, or of messages.
 */
static bool
is_kept_from(const uint8_t *identifier, place_t place)
{
#ifdef SMLM_BLUETOOTH_CHECK_SEED_SHORT_ALONE
	/* Seeded fault: a kept identifier is looked for as two bytes alone. */
	const uint32_t number = (uint32_t)identifier[0] << 8 | identifier[1];
#else
	const uint32_t number = (uint32_t)identifier[2] << 8 | identifier[3];
#endif
	smlm_bluetooth_kept_info_t kept = { 0 };

#ifdef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_COUNT
	if (is_of_console(identifier, place))
		return (true);
#endif
	if (place == SERVICE && is_of_messages(identifier))
		return (true);
	if (!smlm_bluetooth_is_short(identifier))
		return (false);
	for (uint32_t i = 1; i <= SMLM_BLUETOOTH_KEPT_COUNT; i++) {
		smlm_bluetooth_kept_lookup(i, &kept);
		if (kept.first <= number && number <= kept.last &&
		    (place == SERVICE ? kept.service : kept.characteristic))
			return (true);
	}
	return (false);
}

static bool
is_text(string_t s)
{
	return (smlm_utf8_valid(s.bytes, s.count));
}

static bool
has_zero(string_t s)
{
	for (uint32_t i = 0; i < s.count; i++) {
		if (s.bytes[i] == 0)
			return (true);
	}
	return (false);
}

/* The whole identifiers of a list; what is left of one at its end is none. */
static uint32_t
listed_count(string_t listed)
{
	return (listed.count / SMLM_BLUETOOTH_IDENTIFIER_BYTES);
}

static const uint8_t *
listed_at(string_t listed, uint32_t index)
{
	return (&listed.bytes[index * SMLM_BLUETOOTH_IDENTIFIER_BYTES]);
}

static bool
lists_one_twice(string_t listed)
{
	for (uint32_t i = 1; i < listed_count(listed); i++) {
		for (uint32_t j = 0; j < i; j++) {
			if (is_same(listed_at(listed, i), listed_at(listed, j)))
				return (true);
		}
	}
	return (false);
}

static bool
lists_unstated(const radio_t *radio, string_t listed)
{
	for (uint32_t i = 0; i < listed_count(listed); i++) {
		if (!is_stated(radio, listed_at(listed, i)))
			return (true);
	}
	return (false);
}

/* Data goes out under an identifier or a company's number, or there is none. */
static bool
misstates_data(int64_t key_bytes, int64_t bytes)
{
	switch (key_bytes) {
	case 0:
		return (bytes != 0);
	case SMLM_BLUETOOTH_COMPANY_BYTES:
	case SMLM_BLUETOOTH_IDENTIFIER_BYTES:
		return (bytes == 0);
	default:
		return (true);
	}
}

/* Whether both packets fit with data of the greatest length. */
static bool
packets_fit(const radio_t *radio, const smlm_unit_binding_t *b)
{
	const string_t name = string_of(b, OF_ADVERTISEMENT(name));
	const string_t listed = string_of(b, OF_ADVERTISEMENT(listed));
	const string_t key = string_of(b, OF_ADVERTISEMENT(key));
	const uint32_t bytes = (uint32_t)b->parameters[OF_ADVERTISEMENT(bytes)];
	const uint8_t *services[MOST];
	smlm_advertisement_lines_t lines = {
		.name = name.bytes, .name_bytes = name.count,
		.listed = listed.bytes, .listed_bytes = listed.count,
		.key = key.bytes, .key_bytes = key.count,
		.services = services, .data_bytes = bytes };
	const smlm_advertisement_data_t data = { .count = bytes,
	    .present = key.count != 0 };
	smlm_advertisement_packets_t packets;

	for (uint32_t i = 0; i < radio->count; i++) {
		if (is_characteristic(&radio->at[i]))
			services[lines.service_count++] =
			    string_of(&radio->at[i],
			    OF_CHARACTERISTIC(service)).bytes;
	}
	smlm_advertisement_lay(&lines, &data, &packets);
	return (packets.advertisement.count <= SMLM_BLUETOOTH_PACKET_BYTES &&
	    packets.scan_answer.count <= SMLM_BLUETOOTH_PACKET_BYTES);
}

/*
 * Whether a place that the binding states has an identifier that the firmware
 * keeps from it.  The data's is held to what a service's is.
 */
static bool
states_kept(const smlm_unit_binding_t *b)
{
	string_t service, identifier, key;

	if (is_characteristic(b)) {
		service = string_of(b, OF_CHARACTERISTIC(service));
		identifier = string_of(b, OF_CHARACTERISTIC(identifier));
		return (is_kept_from(service.bytes, SERVICE) ||
		    is_kept_from(identifier.bytes, CHARACTERISTIC));
	}
	key = string_of(b, OF_ADVERTISEMENT(key));
	return (key.count == SMLM_BLUETOOTH_IDENTIFIER_BYTES &&
	    is_kept_from(key.bytes, SERVICE));
}

/*
 * Whether the binding breaks the rule.  All rules but the first are of one kind
 * of binding, which a rule asks for before it reads a parameter.
 */
static bool
breaks(const radio_t *radio, const smlm_unit_binding_t *b,
    smlm_bluetooth_check_rule_t rule)
{
	const int64_t *numbers = b->parameters;
	const bool characteristic = is_characteristic(b);
	const bool advertisement = !characteristic;

	switch (rule) {
	case SMLM_BLUETOOTH_CHECK_RULE_IDENTIFIER_KEPT:
		return (states_kept(b));
	case SMLM_BLUETOOTH_CHECK_RULE_PHONE_MAY_NOTHING:
		return (characteristic &&
		    numbers[OF_CHARACTERISTIC(read)] == 0 &&
		    numbers[OF_CHARACTERISTIC(write)] == 0 &&
		    numbers[OF_CHARACTERISTIC(notify)] == 0);
	case SMLM_BLUETOOTH_CHECK_RULE_FIRST_TOO_LONG:
		return (characteristic && numbers[OF_CHARACTERISTIC(first)] >
		    numbers[OF_CHARACTERISTIC(bytes)]);
	case SMLM_BLUETOOTH_CHECK_RULE_DESCRIPTION_NOT_TEXT:
		return (characteristic &&
		    !is_text(string_of(b, OF_CHARACTERISTIC(description))));
	case SMLM_BLUETOOTH_CHECK_RULE_NAME_NOT_TEXT:
		return (advertisement &&
		    !is_text(string_of(b, OF_ADVERTISEMENT(name))));
	case SMLM_BLUETOOTH_CHECK_RULE_NAME_WITH_ZERO:
		return (advertisement &&
		    has_zero(string_of(b, OF_ADVERTISEMENT(name))));
	case SMLM_BLUETOOTH_CHECK_RULE_DATA_MISSTATED:
		return (advertisement &&
		    misstates_data(numbers[OF_ADVERTISEMENT(key)],
		    numbers[OF_ADVERTISEMENT(bytes)]));
	case SMLM_BLUETOOTH_CHECK_RULE_DATA_WITHOUT_HOLDER:
		return (advertisement && b->setting == 1 &&
		    numbers[OF_ADVERTISEMENT(bytes)] != 0);
	case SMLM_BLUETOOTH_CHECK_RULE_HOLDER_WITHOUT_DATA:
		return (advertisement && b->setting == 0 &&
		    numbers[OF_ADVERTISEMENT(bytes)] == 0);
	case SMLM_BLUETOOTH_CHECK_RULE_LIST_CUT:
		return (advertisement && numbers[OF_ADVERTISEMENT(listed)] %
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES != 0);
	case SMLM_BLUETOOTH_CHECK_RULE_LISTED_TWICE:
		return (advertisement &&
		    lists_one_twice(string_of(b, OF_ADVERTISEMENT(listed))));
	case SMLM_BLUETOOTH_CHECK_RULE_LISTED_UNSTATED:
		return (advertisement && lists_unstated(radio,
		    string_of(b, OF_ADVERTISEMENT(listed))));
	case SMLM_BLUETOOTH_CHECK_RULE_SERVICE_OF_TWO_APPS:
		return (characteristic && is_shared_by_request(radio,
		    string_of(b, OF_CHARACTERISTIC(service)).bytes, b->app));
	case SMLM_BLUETOOTH_CHECK_RULE_PACKET_TOO_LONG:
		return (advertisement && !packets_fit(radio, b));
	}
	return (false);
}

uint32_t
smlm_bluetooth_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	radio_t radio = { .count = bindings->count };
	uint32_t judged;

	*index = bindings->count - 1;
	if (bindings->count > MOST)
		return (SMLM_BLUETOOTH_CHECK_TABLE);
	for (uint32_t i = 0; i < radio.count; i++) {
		bindings->at(bindings->of, i, &radio.at[i]);
		if (!is_characteristic(&radio.at[i]) &&
		    !is_advertisement(&radio.at[i]))
			return (SMLM_BLUETOOTH_CHECK_TABLE);
	}
	judged = radio.at[radio.count - 1].app;
	for (uint32_t rule = 1; rule <= SMLM_BLUETOOTH_CHECK_RULE_COUNT;
	    rule++) {
#ifdef SMLM_BLUETOOTH_CHECK_SEED_WITHOUT
		/* Seeded fault: the rule of this number is not asked. */
		if (rule == SMLM_BLUETOOTH_CHECK_SEED_WITHOUT)
			continue;
#endif
		for (uint32_t i = 0; i < radio.count; i++) {
			if (radio.at[i].app != judged ||
			    !breaks(&radio, &radio.at[i], rule))
				continue;
			*index = i;
			return (rule);
		}
	}
	return (0);
}
