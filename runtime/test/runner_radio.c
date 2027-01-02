/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' radio for messages between boards: runner_radio.h. */

#include "runner_radio.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "messages_device.h"
#include "runner_streams.h"
#include "smlm_radio_message_vectors.h"

enum {
	SEND = SMLM_KINDS_OPERATION_Packet_messages_send,
	TAKE = SMLM_KINDS_OPERATION_Packet_messages_take,
	TIMES = SMLM_BLUETOOTH_MESSAGE_TIMES,
	TEXT = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT,
	NAMED = SMLM_BLUETOOTH_MESSAGE_FORM_NAMED,
	BURST = 10,
	TURN_TICKS = 33
};

static smlm_messages_device_t		messages;
static runner_device_state_t	holder;
static const uint8_t		*room;	/* of the message that the program writes */

static uint64_t	moment;		/* up to which the air has been played */
static uint64_t	sent_at;	/* when the message on its way has left, or 0 */
static uint32_t	number = 1000;	/* of the other board's last message, far from the strangers' */
static uint32_t	turns;		/* of a burst, still to come */
static uint64_t	turn_at;

/* ---- the other board ---- */

static void
say(const smlm_message_t *message, uint32_t times)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];
	const uint32_t bytes = smlm_message_lay(message, data);

	for (uint32_t i = 0; i < times; i++)
		(void)smlm_messages_hear_for(&messages, data, bytes);
}

static void
say_bytes(uint32_t its_number, uint8_t form, const char *content, uint32_t bytes)
{
	smlm_message_t message = { .header = { .number = its_number, .content_bytes = bytes,
	    .group = RUNNER_RADIO_GROUP, .parts = 1, .form = form } };

	memcpy(message.content, content, bytes);
	say(&message, 1);
}

static void
say_strangers(void)
{
	for (size_t i = 0; i < sizeof(smlm_radio_message_vectors) /
	    sizeof(smlm_radio_message_vectors[0]); i++)
		(void)smlm_messages_hear_for(&messages, smlm_radio_message_vectors[i].data,
		    smlm_radio_message_vectors[i].bytes);
	say_bytes(++number, TEXT, "a\xff", 2);
	say_bytes(++number, NAMED, "\1\0\0\0\x80", 5);
	say_bytes(++number, NAMED, "\1\0\0\0caf\xc3", 8);
}

static void
say_turn(void)
{
	for (uint32_t i = 0; i < BURST; i++) {
		const char digit = (char)('0' + i);

		say_bytes(number - i, TEXT, &digit, 1);
	}
	turns--;
	turn_at += TURN_TICKS;
}

static bool
is_text(const smlm_message_t *message, const char *text)
{
	return (message->header.form == TEXT && message->header.content_bytes == strlen(text) &&
	    memcmp(message->content, text, strlen(text)) == 0);
}

static void
other_board_hears(const smlm_message_t *heard)
{
	smlm_message_t message = *heard;

	if (is_text(heard, "hush"))
		return;
	if (is_text(heard, "strangers")) {
		say_strangers();
		return;
	}
	if (is_text(heard, "burst")) {
		number += BURST;
		turns = TIMES;
		turn_at = moment;
		return;
	}
	message.header.number = ++number;
	say(&message, TIMES - 1 + TIMES / 2);
}

void
runner_radio_until(uint64_t now)
{
	const smlm_message_going_t *next;

	while (turns > 0 && turn_at <= now)
		say_turn();
	while ((next = smlm_messages_next(&messages)) != NULL) {
		if (sent_at == 0)
			sent_at = moment + SMLM_BLUETOOTH_MESSAGE_SPREAD_MS;
		if (sent_at > now)
			break;
		moment = sent_at;
		sent_at = 0;
		other_board_hears(&next->message);
		smlm_messages_done(&messages);
	}
	moment = now;
}

/* ---- the device ---- */

static uint64_t
open_send(void *state, uint32_t first, uint32_t second, uint32_t third, smlm_lent_t *lent)
{
	const uint64_t answer = smlm_messages_scopes[SEND].open(state, first, second, third,
	    lent);

	runner_print_opening(&holder, SEND, answer, lent);
	room = lent->room;
	return (answer);
}

static void
close_send(void *state, uint32_t count)
{
	runner_print_act(&holder, "closed", SEND);
	runner_print_bytes("sent", room, count);
	smlm_messages_scopes[SEND].close(state, count);
}

static void
discard_send(void *state)
{
	runner_print_act(&holder, "closed", SEND);
	puts(" nothing");
	smlm_messages_scopes[SEND].discard(state);
}

static uint64_t
open_take(void *state, uint32_t first, uint32_t second, uint32_t third, smlm_lent_t *lent)
{
	const uint64_t answer = smlm_messages_scopes[TAKE].open(state, first, second, third,
	    lent);

	runner_print_opening(&holder, TAKE, answer, lent);
	return (answer);
}

static void
close_take(void *state, uint32_t count)
{
	runner_print_act(&holder, "closed", TAKE);
	puts(" whole");
	smlm_messages_scopes[TAKE].close(state, count);
}

static void
reset(void *state, uint32_t end)
{
	printf("%" PRIu32 " 0 left %" PRIu32 " drain\n", holder.slot, holder.place);
	smlm_messages_reset(state, end);
}

static const smlm_scope_t scopes[SMLM_KINDS_OPERATIONS_Packet_messages] = {
	[SEND] = { .open = open_send, .close = close_send, .discard = discard_send },
	[TAKE] = { .open = open_take, .close = close_take }
};

void
runner_radio_of(const runner_device_state_t *held, smlm_device_t *device)
{
	holder = *held;
	smlm_messages_configure(&messages, device->ready, RUNNER_RADIO_GROUP);
	device->calls = smlm_messages_calls;
	device->scopes = scopes;
	device->reset = reset;
	device->state = &messages;
}
