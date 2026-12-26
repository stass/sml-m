/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The packets of a board that advertises: packets.h.
 *
 * A packet is a row of fields, each its length, its type and its content.  A
 * field is opened, its content is put behind it, and closing it writes the
 * length, so nothing counts a field's bytes beside those that were put.
 */

#include "packets.h"

/* Counts a byte, and keeps it where the packet has room. */
static void
put(smlm_advertisement_packet_t *p, uint8_t byte)
{
	if (p->count < SMLM_BLUETOOTH_PACKET_BYTES)
		p->bytes[p->count] = byte;
	p->count++;
}

static void
put_bytes(smlm_advertisement_packet_t *p, const uint8_t *bytes, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		put(p, bytes[i]);
}

/* A number goes out low byte first, and is stated high byte first. */
static void
put_number(smlm_advertisement_packet_t *p, const uint8_t *bytes, uint32_t count)
{
	for (uint32_t i = count; i > 0; i--)
		put(p, bytes[i - 1]);
}

/* Begins a field and answers where it stands. */
static uint32_t
open_field(smlm_advertisement_packet_t *p, smlm_bluetooth_packet_field_t field)
{
	smlm_bluetooth_packet_field_info_t info = { 0 };
	const uint32_t at = p->count;

	smlm_bluetooth_packet_field_lookup(field, &info);
	put(p, 0);
	put(p, info.code);
	return (at);
}

/* The length of a field counts what is behind it. */
static void
close_field(smlm_advertisement_packet_t *p, uint32_t at)
{
	if (at < SMLM_BLUETOOTH_PACKET_BYTES)
		p->bytes[at] = (uint8_t)(p->count - at - 1);
}

/* Whether the bytes are those that lower-case hexadecimal digits write. */
static bool
are_digits(const uint8_t *bytes, const char *digits)
{
	static const char digit[] = "0123456789abcdef";

	for (uint32_t i = 0; digits[2 * i] != '\0'; i++) {
		if (digits[2 * i] != digit[bytes[i] >> 4] ||
		    digits[2 * i + 1] != digit[bytes[i] & 0xF])
			return (false);
	}
	return (true);
}

/*
 * Whether an identifier has a short form, its third and fourth bytes, in which
 * it then goes out.
 */
static bool
is_short(const uint8_t *identifier)
{
	return (identifier[0] == 0 && identifier[1] == 0 &&
	    are_digits(&identifier[4], SMLM_BLUETOOTH_BASE_END));
}

static void
put_identifier(smlm_advertisement_packet_t *p, const uint8_t *identifier)
{
	if (is_short(identifier))
		put_number(p, &identifier[2], SMLM_BLUETOOTH_SHORT_BYTES);
	else
		put_number(p, identifier, SMLM_BLUETOOTH_IDENTIFIER_BYTES);
}

/* The whole identifiers of the list. */
static uint32_t
listed_count(const smlm_advertisement_lines_t *lines)
{
	return (lines->listed_bytes / SMLM_BLUETOOTH_IDENTIFIER_BYTES);
}

static const uint8_t *
listed_at(const smlm_advertisement_lines_t *lines, uint32_t index)
{
	return (&lines->listed[index * SMLM_BLUETOOTH_IDENTIFIER_BYTES]);
}

static bool
is_listed(const smlm_advertisement_lines_t *lines, const uint8_t *identifier)
{
	for (uint32_t i = 0; i < listed_count(lines); i++) {
		if (__builtin_memcmp(listed_at(lines, i), identifier,
		    SMLM_BLUETOOTH_IDENTIFIER_BYTES) == 0)
			return (true);
	}
	return (false);
}

/* Whether every service of the board that has this width is listed. */
static bool
is_complete(const smlm_advertisement_lines_t *lines, bool of_short)
{
	for (uint32_t i = 0; i < lines->service_count; i++) {
		if (is_short(lines->services[i]) == of_short &&
		    !is_listed(lines, lines->services[i]))
			return (false);
	}
	return (true);
}

/* The field for the list of one width. */
static smlm_bluetooth_packet_field_t
list_field(const smlm_advertisement_lines_t *lines, bool of_short)
{
	bool complete = is_complete(lines, of_short);

#ifdef SMLM_ADVERTISEMENT_SEED_ALWAYS_COMPLETE
	/* Seeded fault: a list that leaves a service out says that it is all. */
	complete = true;
#endif
	if (of_short)
		return (complete ?
		    SMLM_BLUETOOTH_PACKET_FIELD_SHORT_LIST_COMPLETE :
		    SMLM_BLUETOOTH_PACKET_FIELD_SHORT_LIST_INCOMPLETE);
	return (complete ? SMLM_BLUETOOTH_PACKET_FIELD_LONG_LIST_COMPLETE :
	    SMLM_BLUETOOTH_PACKET_FIELD_LONG_LIST_INCOMPLETE);
}

/* The list of one width, which has no field where it names nothing. */
static void
put_list(smlm_advertisement_packet_t *p,
    const smlm_advertisement_lines_t *lines, bool of_short)
{
	uint32_t opened = 0;
	bool empty = true;

	for (uint32_t i = 0; i < listed_count(lines); i++) {
		const uint8_t *identifier = listed_at(lines, i);

		if (is_short(identifier) != of_short)
			continue;
		if (empty)
			opened = open_field(p, list_field(lines, of_short));
		empty = false;
		put_identifier(p, identifier);
	}
	if (!empty)
		close_field(p, opened);
}

/* A board without a characteristic only sends: nobody connects to it. */
static void
put_flags(smlm_advertisement_packet_t *p,
    const smlm_advertisement_lines_t *lines)
{
	smlm_bluetooth_sort_info_t info = { 0 };
	const uint32_t at = open_field(p, SMLM_BLUETOOTH_PACKET_FIELD_FLAGS);

	smlm_bluetooth_sort_lookup(lines->service_count > 0 ?
	    SMLM_BLUETOOTH_SORT_CONNECTABLE : SMLM_BLUETOOTH_SORT_BROADCASTER,
	    &info);
	put(p, info.flags);
	close_field(p, at);
}

static void
put_data(smlm_advertisement_packet_t *p,
    const smlm_advertisement_lines_t *lines,
    const smlm_advertisement_data_t *data)
{
	uint32_t at;

	if (!data->present)
		return;
	if (lines->key_bytes == SMLM_BLUETOOTH_COMPANY_BYTES) {
		at = open_field(p, SMLM_BLUETOOTH_PACKET_FIELD_DATA_OF_COMPANY);
		put_number(p, lines->key, lines->key_bytes);
	} else if (lines->key_bytes == SMLM_BLUETOOTH_IDENTIFIER_BYTES) {
		at = open_field(p, is_short(lines->key) ?
		    SMLM_BLUETOOTH_PACKET_FIELD_DATA_OF_SHORT :
		    SMLM_BLUETOOTH_PACKET_FIELD_DATA_OF_LONG);
		put_identifier(p, lines->key);
	} else {
		return;
	}
	put_bytes(p, data->bytes, data->count);
	close_field(p, at);
}

static void
put_name(smlm_advertisement_packet_t *p,
    const smlm_advertisement_lines_t *lines)
{
	uint32_t at, count = lines->name_bytes;

#ifdef SMLM_ADVERTISEMENT_SEED_NAME_CUT
	/* Seeded fault: a name that is cut, here one byte before it must be. */
	if (count >= SMLM_BLUETOOTH_NAME_BYTES)
		count = SMLM_BLUETOOTH_NAME_BYTES - 1;
#endif
	at = open_field(p, SMLM_BLUETOOTH_PACKET_FIELD_NAME);
	put_bytes(p, lines->name, count);
	close_field(p, at);
}

void
smlm_advertisement_lay(const smlm_advertisement_lines_t *lines,
    const smlm_advertisement_data_t *data,
    smlm_advertisement_packets_t *packets)
{
	smlm_advertisement_packet_t *p = &packets->advertisement;

	/* Nothing of an earlier packet stays behind the end of a shorter one. */
	*packets = (smlm_advertisement_packets_t){ 0 };
	put_flags(p, lines);
	put_data(p, lines, data);
	put_list(p, lines, true);	/* the short identifiers */
	put_list(p, lines, false);	/* the long ones */
	put_name(&packets->scan_answer, lines);
}
