/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Messages between boards: messages.h. */

#include "messages.h"

#include "identifier.h"

enum {
	FORM_AT = SMLM_BLUETOOTH_MESSAGE_HEADER_AT + SMLM_BLUETOOTH_HEADER_FIELD_FORM,
	GROUP_AT = SMLM_BLUETOOTH_MESSAGE_HEADER_AT + SMLM_BLUETOOTH_HEADER_FIELD_GROUP,
	NUMBER_AT = SMLM_BLUETOOTH_MESSAGE_HEADER_AT + SMLM_BLUETOOTH_HEADER_FIELD_NUMBER,
	PART_AT = SMLM_BLUETOOTH_MESSAGE_HEADER_AT + SMLM_BLUETOOTH_HEADER_FIELD_PART,
	PARTS_AT = SMLM_BLUETOOTH_MESSAGE_HEADER_AT + SMLM_BLUETOOTH_HEADER_FIELD_PARTS,
	CONTENT_AT = SMLM_BLUETOOTH_MESSAGE_CONTENT_AT,
};

/*
 * A byte of what stands in front of the header of every message, behind the field's
 * length: the type of data under a long identifier, and the identifier as it is sent,
 * its last byte first.
 */
static uint8_t
start_byte(uint32_t at)
{
	smlm_bluetooth_packet_field_info_t field = { 0 };

	if (at > 1)
		return (smlm_bluetooth_identifier_byte(SMLM_BLUETOOTH_MESSAGE_IDENTIFIER,
		    SMLM_BLUETOOTH_MESSAGE_HEADER_AT - 1 - at));
	(void)smlm_bluetooth_packet_field_lookup(SMLM_BLUETOOTH_PACKET_FIELD_DATA_OF_LONG,
	    &field);
	return (field.code);
}

uint32_t
smlm_message_lay(const smlm_message_t *message, uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES])
{
	const smlm_message_header_t *h = &message->header;
	const uint32_t bytes = CONTENT_AT + h->content_bytes;

	data[0] = (uint8_t)(bytes - 1);
	for (uint32_t at = 1; at < SMLM_BLUETOOTH_MESSAGE_HEADER_AT; at++)
		data[at] = start_byte(at);
	data[FORM_AT] = h->form;
	data[GROUP_AT] = h->group;
	for (uint32_t i = 0; i < sizeof(h->number); i++)
		data[NUMBER_AT + i] = (uint8_t)(h->number >> (8 * i));
	data[PART_AT] = h->part;
	data[PARTS_AT] = h->parts;
	__builtin_memcpy(&data[CONTENT_AT], message->content, h->content_bytes);
	return (bytes);
}

bool
smlm_message_form_has(uint8_t form, uint32_t part, uint32_t parts, uint32_t content_bytes)
{
	smlm_bluetooth_message_form_info_t info;

	return (smlm_bluetooth_message_form_lookup(form, &info) && part < parts &&
	    parts <= info.parts && content_bytes >= info.least && content_bytes <= info.most);
}

bool
smlm_message_form_is_voice(uint8_t form)
{
	smlm_bluetooth_message_form_info_t info;

	return (smlm_bluetooth_message_form_lookup(form, &info) && info.voice != 0);
}

bool
smlm_message_read(const uint8_t *data, uint32_t bytes, smlm_message_header_t *header)
{
	if (bytes < CONTENT_AT || bytes > SMLM_BLUETOOTH_MESSAGE_BYTES ||
	    data[0] != bytes - 1)
		return (false);
	for (uint32_t at = 1; at < SMLM_BLUETOOTH_MESSAGE_HEADER_AT; at++) {
		if (data[at] != start_byte(at))
			return (false);
	}
	if (!smlm_message_form_has(data[FORM_AT], data[PART_AT], data[PARTS_AT],
	    bytes - CONTENT_AT))
		return (false);
	*header = (smlm_message_header_t){
		.form = data[FORM_AT],
		.group = data[GROUP_AT],
		.part = data[PART_AT],
		.parts = data[PARTS_AT],
		.content_bytes = bytes - CONTENT_AT,
	};
	for (uint32_t i = 0; i < sizeof(header->number); i++)
		header->number |= (uint32_t)data[NUMBER_AT + i] << (8 * i);
	return (true);
}

static bool
is_remembered(const smlm_messages_heard_t *heard, uint32_t number)
{
	for (uint32_t i = 0; i < heard->number_count; i++) {
		if (heard->numbers[i] == number)
			return (true);
	}
	return (false);
}

static void
remember(smlm_messages_heard_t *heard, uint32_t number)
{
	heard->numbers[heard->next] = number;
	heard->next = (heard->next + 1) % SMLM_BLUETOOTH_MESSAGES_REMEMBERED;
	if (heard->number_count < SMLM_BLUETOOTH_MESSAGES_REMEMBERED)
		heard->number_count++;
}

smlm_message_fate_t
smlm_messages_hear(smlm_messages_heard_t *heard, uint8_t group, const uint8_t *data,
    uint32_t bytes)
{
	smlm_message_header_t header;
	smlm_message_t *room;

	if (!smlm_message_read(data, bytes, &header) ||
	    smlm_message_form_is_voice(header.form) != heard->is_voice)
		return (SMLM_MESSAGE_NONE);
	if (header.group != group)
		return (SMLM_MESSAGE_OTHER_GROUP);
#ifndef SMLM_MESSAGES_SEED_REPEAT_IS_NEW
	/* Seeded fault: without this, each repeat is a message. */
	if (is_remembered(heard, header.number))
		return (SMLM_MESSAGE_REPEAT);
#endif
#ifdef SMLM_MESSAGES_SEED_NOTED_BEFORE_ROOM
	/* Seeded fault: a message that finds no room is taken for one that was heard. */
	remember(heard, header.number);
#endif
	if (heard->count == SMLM_BLUETOOTH_MESSAGES_IN)
		return (SMLM_MESSAGE_NO_ROOM);
	room = &heard->waiting[(heard->first + heard->count) % SMLM_BLUETOOTH_MESSAGES_IN];
	room->header = header;
	__builtin_memcpy(room->content, &data[CONTENT_AT], header.content_bytes);
	heard->count++;
#ifndef SMLM_MESSAGES_SEED_NOTED_BEFORE_ROOM
	if (!heard->is_voice)
		remember(heard, header.number);
#endif
	return (SMLM_MESSAGE_NEW);
}

void
smlm_messages_end_voice(smlm_messages_heard_t *heard, uint32_t number)
{
	if (!is_remembered(heard, number))
		remember(heard, number);
}

smlm_message_t *
smlm_messages_oldest_heard(smlm_messages_heard_t *heard)
{
#ifndef SMLM_MESSAGES_SEED_OVER_BUT_WAITS
	/* Seeded fault: without this, what waits of a voice that is over begins it anew. */
	while (heard->is_voice && heard->count > 0 &&
	    is_remembered(heard, heard->waiting[heard->first].header.number))
		smlm_messages_drop_heard(heard);
#endif
	return (heard->count == 0 ? NULL : &heard->waiting[heard->first]);
}

void
smlm_messages_drop_heard(smlm_messages_heard_t *heard)
{
	heard->first = (heard->first + 1) % SMLM_BLUETOOTH_MESSAGES_IN;
	heard->count--;
}

void
smlm_messages_forget_heard(smlm_messages_heard_t *heard)
{
	heard->first = heard->count = 0;
	heard->number_count = heard->next = 0;
}

uint32_t
smlm_message_moment(uint32_t start, uint32_t chance)
{
	const uint32_t part = SMLM_BLUETOOTH_MESSAGE_SPREAD_MS / SMLM_BLUETOOTH_MESSAGE_TIMES;

	return (start * part + chance % part);
}
