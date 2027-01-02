/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The devices of the kinds Packet.messages and Packet.voice (ports/bluetooth/
 * messages_device.h), through the functions that a board's table has of them and a ready
 * flag: the test plays the program, the air and the driver that sends.
 */

#include <string.h>

#include "bluetooth_port.h"
#include "messages_device.h"
#include "unit.h"

#define	COUNT_OF(a)	(sizeof(a) / sizeof((a)[0]))

enum {
	GROUP = 7,
	TEXT = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT,
	NUMBER = SMLM_BLUETOOTH_MESSAGE_FORM_NUMBER,
	NAMED = SMLM_BLUETOOTH_MESSAGE_FORM_NAMED,
	VOICE = SMLM_BLUETOOTH_MESSAGE_FORM_VOICE,
	HEAD = 8,		/* of a block: number 4, group, part, parts, form */
	IN = SMLM_BLUETOOTH_MESSAGES_IN,
	OUT = SMLM_BLUETOOTH_MESSAGES_OUT,
	TIMES = SMLM_BLUETOOTH_MESSAGE_TIMES
};

static struct {
	smlm_messages_device_t	messages;
	smlm_ready_t	ready;
	int32_t		locks;
	uint32_t	wakes, rings;
} device;

/* ---- the port ---- */

void
smlm_bluetooth_lock(void)
{
	device.locks++;
}

void
smlm_bluetooth_unlock(void)
{
	device.locks--;
}

void
smlm_bluetooth_wake(void)
{
	device.wakes++;
}

void
smlm_bluetooth_ring(void)
{
	device.rings++;
}

/* ---- the program, the air and the driver ---- */

static const smlm_scope_t *
scope_of(uint32_t operation)
{
	return (&smlm_messages_scopes[operation]);
}

static const smlm_scope_t *
send_scope(void)
{
	return (scope_of(SMLM_KINDS_OPERATION_Packet_messages_send));
}

static const smlm_scope_t *
take_scope(void)
{
	return (scope_of(SMLM_KINDS_OPERATION_Packet_messages_take));
}

static void
begin(void)
{
	memset(&device, 0, sizeof(device));
	smlm_messages_configure(&device.messages, &device.ready, GROUP, false);
}

/* Whether the program was told to try since this was asked last. */
static bool
told(void)
{
	const bool was = device.ready.signaled != 0;

	device.ready.signaled = 0;
	return (was);
}

/* The case that the opening answered with, 0 where it lent. */
static uint32_t
open_send(smlm_lent_t *room)
{
	return ((uint32_t)send_scope()->open(&device.messages, 0, 0, 0, room));
}

static uint32_t
open_take(smlm_lent_t *bytes)
{
	return ((uint32_t)take_scope()->open(&device.messages, 0, 0, 0, bytes));
}

/* Sends a form with so many bytes, each of a value, and answers whether there was room. */
static bool
send(uint8_t form, uint32_t content_bytes, uint8_t value)
{
	smlm_lent_t lent = { 0 };

	if (open_send(&lent) != 0)
		return (false);
	lent.room[0] = form;
	memset(&lent.room[1], value, content_bytes);
	send_scope()->close(&device.messages, 1 + content_bytes);
	return (true);
}

/* Takes the oldest, whose first byte of content is answered, or -1 where there is none. */
static int32_t
take(void)
{
	smlm_lent_t lent = { 0 };
	int32_t value;

	if (open_take(&lent) != 0)
		return (-1);
	value = lent.length < 2 ? 0 : lent.bytes[1];
	take_scope()->close(&device.messages, 0);
	return (value);
}

static smlm_message_fate_t
hear(uint32_t number)
{
	const smlm_message_t message = {
		.header = { .number = number, .content_bytes = 1, .group = GROUP,
		    .parts = 1, .form = TEXT },
		.content = { (uint8_t)number },
	};
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];
	const uint32_t bytes = smlm_message_lay(&message, data);

	return (smlm_messages_hear_for(&device.messages, data, bytes));
}

/* The first byte of the message whose turn it is, which the driver is then done with. */
static int32_t
sent(void)
{
	const smlm_message_going_t *next = smlm_messages_next(&device.messages);
	int32_t value;

	if (next == NULL)
		return (-1);
	value = next->message.content[0];
	smlm_messages_done(&device.messages);
	return (value);
}

/* ---- the cases ---- */

/* What goes out is one of the kind's forms, at its least and its most bytes, or nothing. */
static void
test_forms(smlm_unit_t *unit)
{
	static const struct {
		uint8_t		form;
		uint32_t	bytes;
		bool		goes;
	} rows[] = {
		{ TEXT, 0, true }, { TEXT, 124, true }, { NUMBER, 3, false },
		{ NUMBER, 4, true }, { NUMBER, 5, false }, { NAMED, 3, false },
		{ NAMED, 4, true }, { NAMED, 36, true }, { NAMED, 37, false },
		{ 0, 1, false }, { 255, 1, false },
	};
	smlm_lent_t lent;

	for (size_t i = 0; i < COUNT_OF(rows); i++) {
		const smlm_message_going_t *next;

		begin();
		SMLM_CHECK(unit, send(rows[i].form, rows[i].bytes, 0x61));
		next = smlm_messages_next(&device.messages);
		SMLM_CHECK_EQ(unit, next != NULL, rows[i].goes);
		SMLM_CHECK_EQ(unit, device.wakes, rows[i].goes ? 1 : 0);
		if (next == NULL)
			continue;
		SMLM_CHECK_EQ(unit, next->message.header.form, rows[i].form);
		SMLM_CHECK_EQ(unit, next->message.header.content_bytes, rows[i].bytes);
		SMLM_CHECK_EQ(unit, next->message.header.group, GROUP);
		SMLM_CHECK_EQ(unit, next->message.header.part, 0);
		SMLM_CHECK_EQ(unit, next->message.header.parts, 1);
		SMLM_CHECK(unit, !next->once);
	}
	begin();
	SMLM_CHECK_EQ(unit, open_send(&lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, 125);
	lent.room[0] = TEXT;
	send_scope()->close(&device.messages, 0);
	SMLM_CHECK(unit, smlm_messages_next(&device.messages) == NULL);
}

/* A callback that fails sends nothing, and its room is the next one's. */
static void
test_discarded(smlm_unit_t *unit)
{
	smlm_lent_t lent;

	begin();
	SMLM_CHECK_EQ(unit, open_send(&lent), 0);
	lent.room[0] = TEXT;
	send_scope()->discard(&device.messages);
	SMLM_CHECK(unit, smlm_messages_next(&device.messages) == NULL);
	SMLM_CHECK(unit, send(TEXT, 1, 5));
	SMLM_CHECK_EQ(unit, sent(), 5);
}

/* What is lent is the form and the content as they came. */
static void
test_lent_as_heard(smlm_unit_t *unit)
{
	const smlm_message_t message = {
		.header = { .number = 1, .content_bytes = 5, .group = GROUP, .parts = 1,
		    .form = NAMED },
		.content = { 1, 2, 3, 4, 'n' },
	};
	static const uint8_t said[] = { NAMED, 1, 2, 3, 4, 'n' };
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];
	smlm_lent_t lent = { 0 };

	begin();
	SMLM_CHECK_EQ(unit, open_take(&lent),
	    SMLM_KINDS_ERROR_Packet_messages_take_Empty);
	SMLM_CHECK_EQ(unit, smlm_messages_hear_for(&device.messages, data,
	    smlm_message_lay(&message, data)), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, open_take(&lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, sizeof(said));
	SMLM_CHECK_EQ(unit, memcmp(lent.bytes, said, sizeof(said)), 0);
}

/* Ten messages, each said six times, to a program that is late: the first eight wait. */
static void
test_burst(smlm_unit_t *unit)
{
	begin();
	for (uint32_t time = 0; time < TIMES; time++) {
		for (uint32_t number = 1; number <= 10; number++) {
			const smlm_message_fate_t fate = hear(number);

			SMLM_CHECK_EQ(unit, fate, number > IN ? SMLM_MESSAGE_NO_ROOM :
			    time == 0 ? SMLM_MESSAGE_NEW : SMLM_MESSAGE_REPEAT);
			SMLM_CHECK_EQ(unit, told(), fate == SMLM_MESSAGE_NEW);
		}
	}
	SMLM_CHECK_EQ(unit, take(), 1);
	SMLM_CHECK_EQ(unit, hear(10), SMLM_MESSAGE_NEW);
	for (int32_t number = 2; number <= IN; number++)
		SMLM_CHECK_EQ(unit, take(), number);
	SMLM_CHECK_EQ(unit, take(), 10);
	SMLM_CHECK_EQ(unit, take(), -1);
}

/* One span at a time, and the answers say which operation has to wait. */
static void
test_one_span(smlm_unit_t *unit)
{
	smlm_lent_t lent, other;

	begin();
	(void)hear(1);
	SMLM_CHECK_EQ(unit, open_take(&lent), 0);
	SMLM_CHECK_EQ(unit, open_take(&other), SMLM_KINDS_ERROR_Packet_messages_take_Empty);
	SMLM_CHECK_EQ(unit, open_send(&other), SMLM_KINDS_ERROR_Packet_messages_send_Busy);
	/* What comes meanwhile leaves the lent one as it is. */
	for (uint32_t number = 2; number <= IN + 1; number++)
		(void)hear(number);
	SMLM_CHECK_EQ(unit, lent.bytes[1], 1);
	take_scope()->close(&device.messages, 0);
	SMLM_CHECK_EQ(unit, take(), 2);
	SMLM_CHECK_EQ(unit, open_send(&lent), 0);
	SMLM_CHECK_EQ(unit, open_take(&other), SMLM_KINDS_ERROR_Packet_messages_take_Empty);
	SMLM_CHECK_EQ(unit, open_send(&other), SMLM_KINDS_ERROR_Packet_messages_send_Busy);
}

/* The program writes one message while the driver is done with another. */
static void
test_sent_while_lent(smlm_unit_t *unit)
{
	smlm_lent_t lent;

	begin();
	SMLM_CHECK(unit, send(TEXT, 1, 1));
	SMLM_CHECK_EQ(unit, open_send(&lent), 0);
	lent.room[0] = TEXT;
	lent.room[1] = 2;
	SMLM_CHECK_EQ(unit, sent(), 1);
	send_scope()->close(&device.messages, 2);
	SMLM_CHECK_EQ(unit, sent(), 2);
}

/* An attempt is owed where one that failed could succeed, and for nothing else. */
static void
test_signals(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(TEXT, 1, 1) && send(TEXT, 1, 2));
	(void)sent();
	SMLM_CHECK(unit, !told());
	SMLM_CHECK(unit, send(TEXT, 1, 3) && !send(TEXT, 1, 4));
	SMLM_CHECK(unit, !told());
	(void)sent();
	SMLM_CHECK(unit, told());
	(void)sent();
	SMLM_CHECK(unit, !told());
	(void)hear(1);
	(void)hear(2);
	SMLM_CHECK(unit, told());
	(void)take();
	SMLM_CHECK(unit, told());
	(void)take();
	SMLM_CHECK(unit, !told());
	SMLM_CHECK_EQ(unit, device.locks, 0);
}

/* A holder's end: with all of its rooms full, and with a span lent in each direction. */
static void
test_reset(smlm_unit_t *unit)
{
	const uint8_t drain = smlm_messages_ends[0];
	smlm_lent_t lent;

	begin();
	for (uint32_t number = 1; number <= IN; number++)
		(void)hear(number);
	SMLM_CHECK(unit, send(TEXT, 1, 1) && send(TEXT, 1, 2) && !send(TEXT, 1, 3));
	SMLM_CHECK_EQ(unit, open_take(&lent), 0);
	smlm_messages_reset(&device.messages, drain);
	(void)told();
	SMLM_CHECK_EQ(unit, take(), -1);
	/* What the last holder heard is new to this one. */
	SMLM_CHECK_EQ(unit, hear(3), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, take(), 3);
	(void)told();
	/* The refusal was the last holder's.  This one is told of its own. */
	SMLM_CHECK_EQ(unit, sent(), 1);
	SMLM_CHECK(unit, !told());
	SMLM_CHECK(unit, send(TEXT, 1, 4));
	SMLM_CHECK_EQ(unit, sent(), 2);
	SMLM_CHECK_EQ(unit, sent(), 4);

	SMLM_CHECK_EQ(unit, open_send(&lent), 0);
	lent.room[0] = TEXT;
	smlm_messages_reset(&device.messages, drain);
	smlm_messages_reset(&device.messages, drain);
	SMLM_CHECK_EQ(unit, sent(), -1);
	SMLM_CHECK(unit, send(TEXT, 1, 5));
	SMLM_CHECK_EQ(unit, sent(), 5);
}

/* What was heard and what waits to be sent, in the plainest way, beside the device. */
typedef struct model {
	uint8_t		in[IN], out[OUT];
	uint32_t	in_count, out_count;
} model_t;

static uint8_t
first_of(uint8_t queue[], uint32_t *count)
{
	const uint8_t first = queue[0];

	memmove(&queue[0], &queue[1], --*count);
	return (first);
}

/* Random runs: what is taken and sent is what found room, in its order, and no other. */
static void
test_random(smlm_unit_t *unit)
{
	model_t model = { 0 };
	uint32_t chance = 1, number = 0;
	bool waits_for_room = false, waits_for_message = false;

	begin();
	for (uint32_t step = 0; step < 200000; step++) {
		chance = chance * 1103515245u + 12345u;
		switch ((chance >> 16) % 6) {
		case 0:
		case 1:
			number++;
			SMLM_CHECK_EQ(unit, hear(number), model.in_count == IN ?
			    SMLM_MESSAGE_NO_ROOM : SMLM_MESSAGE_NEW);
			if (model.in_count < IN)
				model.in[model.in_count++] = (uint8_t)number;
			break;
		case 2:
			if (model.in_count == 0) {
				SMLM_CHECK_EQ(unit, take(), -1);
				waits_for_message = true;
			} else
				SMLM_CHECK_EQ(unit, take(),
				    first_of(model.in, &model.in_count));
			break;
		case 3:
			if (model.out_count == OUT) {
				SMLM_CHECK(unit, !send(TEXT, 1, (uint8_t)step));
				waits_for_room = true;
			} else {
				SMLM_CHECK(unit, send(TEXT, 1, (uint8_t)step));
				model.out[model.out_count++] = (uint8_t)step;
			}
			break;
		case 4:
			if (model.out_count > 0)
				SMLM_CHECK_EQ(unit, sent(),
				    first_of(model.out, &model.out_count));
			break;
		default:
			if (chance >> 28 != 0)
				break;
			smlm_messages_reset(&device.messages, smlm_messages_ends[0]);
			model.in_count = 0;
			waits_for_room = waits_for_message = false;
			break;
		}
		if ((waits_for_room && model.out_count < OUT) ||
		    (waits_for_message && model.in_count > 0)) {
			SMLM_CHECK(unit, told());
			waits_for_room = waits_for_room && model.out_count == OUT;
			waits_for_message = waits_for_message && model.in_count == 0;
		}
	}
	SMLM_CHECK_EQ(unit, device.locks, 0);
}

/* ---- voices ---- */

static void
begin_voice(void)
{
	memset(&device, 0, sizeof(device));
	smlm_messages_configure(&device.messages, &device.ready, GROUP, true);
}

static const smlm_scope_t *
block_scope(bool takes)
{
	return (&smlm_voice_messages_scopes[takes ?
	    SMLM_KINDS_OPERATION_Packet_voice_takeBlock :
	    SMLM_KINDS_OPERATION_Packet_voice_sendBlock]);
}

static void
drop_voice(uint32_t number)
{
	(void)smlm_voice_messages_calls[SMLM_KINDS_OPERATION_Packet_voice_dropVoice](
	    &device.messages, number, 0, 0);
}

/* Hands over so many bytes of a block of 1, 2, 3 ... behind a header, if there is room. */
static bool
send_block(const uint8_t head[HEAD], uint32_t bytes)
{
	smlm_lent_t lent = { 0 };

	if (block_scope(false)->open(&device.messages, 0, 0, 0, &lent) != 0)
		return (false);
	for (uint32_t i = 0; i < bytes; i++)
		lent.room[i] = i < HEAD ? head[i] : (uint8_t)(i - HEAD + 1);
	block_scope(false)->close(&device.messages, bytes);
	return (true);
}

static smlm_message_fate_t
hear_block(uint32_t number, uint8_t part, uint8_t parts)
{
	const smlm_message_t message = {
		.header = { .number = number, .content_bytes = 4, .group = GROUP,
		    .part = part, .parts = parts, .form = VOICE },
		.content = { part, 2, 3, 4 },
	};
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];
	const uint32_t bytes = smlm_message_lay(&message, data);

	return (smlm_messages_hear_for(&device.messages, data, bytes));
}

/* The part of the oldest block, or -1. */
static int32_t
take_block(void)
{
	smlm_lent_t lent = { 0 };
	int32_t part;

	if (block_scope(true)->open(&device.messages, 0, 0, 0, &lent) != 0)
		return (-1);
	part = lent.bytes[5];
	block_scope(true)->close(&device.messages, 0);
	return (part);
}

/* A block goes out with the program's number and part, in the device's group, or not at all. */
static void
test_blocks_sent(smlm_unit_t *unit)
{
	static const struct {
		uint8_t		head[HEAD];
		uint32_t	bytes;
		bool		goes;
	} rows[] = {
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 0, 1, VOICE }, HEAD + 124, true },
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 254, 255, VOICE }, HEAD, true },
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 1, 1, VOICE }, HEAD + 4, false },
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 0, 0, VOICE }, HEAD + 4, false },
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 0, 1, TEXT }, HEAD + 4, false },
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 0, 1, 0 }, HEAD + 4, false },
		{ { 0x15, 0xcd, 0x5b, 0x07, 99, 0, 1, VOICE }, HEAD - 1, false },
		{ { 0 }, 0, false },
	};

	for (size_t i = 0; i < COUNT_OF(rows); i++) {
		const smlm_message_going_t *next;
		const smlm_message_header_t *header;

		begin_voice();
		SMLM_CHECK(unit, send_block(rows[i].head, rows[i].bytes));
		next = smlm_messages_next(&device.messages);
		SMLM_CHECK_EQ(unit, next != NULL, rows[i].goes);
		SMLM_CHECK_EQ(unit, device.wakes, rows[i].goes ? 1 : 0);
		if (next == NULL)
			continue;
		header = &next->message.header;
		SMLM_CHECK_EQ(unit, header->number, 123456789);
		SMLM_CHECK_EQ(unit, header->group, GROUP);
		SMLM_CHECK_EQ(unit, header->part, rows[i].head[5]);
		SMLM_CHECK_EQ(unit, header->parts, rows[i].head[6]);
		SMLM_CHECK_EQ(unit, header->content_bytes, rows[i].bytes - HEAD);
		SMLM_CHECK(unit, next->once);
		SMLM_CHECK(unit, header->content_bytes == 0 ||
		    (next->message.content[0] == 1 &&
		    next->message.content[header->content_bytes - 1] == header->content_bytes));
	}
	begin();
	SMLM_CHECK(unit, send(VOICE, 124, 1));
	SMLM_CHECK_EQ(unit, sent(), -1);
}

/* Each form is for the kind that has it, and what a program is lent is the header behind. */
static void
test_blocks_heard(smlm_unit_t *unit)
{
	static const uint8_t said[] = { 0x15, 0xcd, 0x5b, 0x07, GROUP, 3, 9, VOICE, 3, 2, 3, 4 };
	smlm_lent_t lent = { 0 };

	begin();
	SMLM_CHECK_EQ(unit, hear_block(1, 0, 1), SMLM_MESSAGE_NONE);
	begin_voice();
	SMLM_CHECK_EQ(unit, hear(1), SMLM_MESSAGE_NONE);
	SMLM_CHECK(unit, !told());
	SMLM_CHECK_EQ(unit, hear_block(123456789, 3, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK(unit, told());
	SMLM_CHECK(unit, block_scope(true)->open(&device.messages, 0, 0, 0, &lent) == 0);
	SMLM_CHECK_EQ(unit, lent.length, sizeof(said));
	SMLM_CHECK_EQ(unit, memcmp(lent.bytes, said, sizeof(said)), 0);
}

/*
 * A voice comes as often as it is said until it is over, and then no block of it, also of
 * those that wait, while another one goes on.
 */
static void
test_voice_dropped(smlm_unit_t *unit)
{
	begin_voice();
	SMLM_CHECK_EQ(unit, hear_block(1, 0, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, hear_block(1, 0, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, hear_block(2, 1, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, hear_block(1, 2, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, take_block(), 0);
	drop_voice(1);
	SMLM_CHECK_EQ(unit, hear_block(1, 3, 9), SMLM_MESSAGE_REPEAT);
	SMLM_CHECK_EQ(unit, take_block(), 1);
	SMLM_CHECK_EQ(unit, take_block(), -1);
	/* The same number once more takes no other's place, and fifteen others leave it. */
	for (uint32_t i = 0; i < 20; i++)
		drop_voice(1);
	for (uint32_t i = 0; i < SMLM_BLUETOOTH_MESSAGES_REMEMBERED - 1; i++)
		drop_voice(100 + i);
	SMLM_CHECK_EQ(unit, hear_block(1, 0, 9), SMLM_MESSAGE_REPEAT);
	drop_voice(99);
	SMLM_CHECK_EQ(unit, hear_block(1, 0, 9), SMLM_MESSAGE_NEW);
	/* The next holder has dropped nothing. */
	smlm_messages_reset(&device.messages, smlm_voice_messages_ends[0]);
	SMLM_CHECK_EQ(unit, take_block(), -1);
	SMLM_CHECK_EQ(unit, hear_block(99, 0, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK_EQ(unit, device.locks, 0);
}

/* A voice that is dropped while a block of it is lent leaves that one as it is. */
static void
test_dropped_while_lent(smlm_unit_t *unit)
{
	smlm_lent_t lent = { 0 };

	begin_voice();
	for (uint8_t part = 0; part < IN; part++)
		SMLM_CHECK_EQ(unit, hear_block(part < 2 ? 1 : 2, part, 9), SMLM_MESSAGE_NEW);
	SMLM_CHECK(unit, block_scope(true)->open(&device.messages, 0, 0, 0, &lent) == 0);
	drop_voice(1);
	SMLM_CHECK_EQ(unit, hear_block(2, 8, 9), SMLM_MESSAGE_NO_ROOM);
	SMLM_CHECK_EQ(unit, lent.bytes[5], 0);
	block_scope(true)->close(&device.messages, 0);
	for (int32_t part = 2; part < IN; part++)
		SMLM_CHECK_EQ(unit, take_block(), part);
	SMLM_CHECK_EQ(unit, take_block(), -1);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_forms),
	SMLM_UNIT_CASE(test_discarded),
	SMLM_UNIT_CASE(test_lent_as_heard),
	SMLM_UNIT_CASE(test_burst),
	SMLM_UNIT_CASE(test_one_span),
	SMLM_UNIT_CASE(test_sent_while_lent),
	SMLM_UNIT_CASE(test_signals),
	SMLM_UNIT_CASE(test_reset),
	SMLM_UNIT_CASE(test_random),
	SMLM_UNIT_CASE(test_blocks_sent),
	SMLM_UNIT_CASE(test_blocks_heard),
	SMLM_UNIT_CASE(test_voice_dropped),
	SMLM_UNIT_CASE(test_dropped_while_lent),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT_OF(cases), argc, argv));
}
