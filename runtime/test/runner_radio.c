/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' radio for messages and voices between boards: runner_radio.h. */

#include "runner_radio.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "messages_device.h"
#include "runner_streams.h"
#include "runner_voice.h"
#include "smlm_radio_message_vectors.h"

enum {
	TIMES = SMLM_BLUETOOTH_MESSAGE_TIMES,
	TEXT = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT,
	NAMED = SMLM_BLUETOOTH_MESSAGE_FORM_NAMED,
	BURST = 10,
	TURN_TICKS = 33
};

/* A device of either kind, which is the first of it, as its operations are handed it. */
typedef struct radio {
	smlm_messages_device_t	device;
	runner_device_state_t	holder;
	const smlm_scope_t	*scopes;	/* the driver's, */
	uint32_t		send, take;	/* and its two */
	const uint8_t		*room;	/* of the message that the program writes */
} radio_t;
static_assert(offsetof(radio_t, device) == 0);

static radio_t texts = { .scopes = smlm_messages_scopes,
	.send = SMLM_KINDS_OPERATION_Packet_messages_send,
	.take = SMLM_KINDS_OPERATION_Packet_messages_take };
static radio_t voices = { .scopes = smlm_voice_messages_scopes,
	.send = SMLM_KINDS_OPERATION_Packet_voice_sendBlock,
	.take = SMLM_KINDS_OPERATION_Packet_voice_takeBlock };

static uint64_t	moment;		/* up to which the air has been played */
static uint64_t	sent_at;	/* when the message on its way has left, or 0 */
static uint32_t	number = 1000;	/* of the other board's last message, far from the strangers' */
static uint32_t	turns;		/* of a burst, still to come */
static uint64_t	turn_at;
static uint64_t	block_sent_at;	/* as sent_at, of a block of a voice */

/* ---- the other board ---- */

static void
say(const smlm_message_t *message, uint32_t times)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];
	const uint32_t bytes = smlm_message_lay(message, data);

	for (uint32_t i = 0; i < times; i++)
		(void)smlm_messages_hear_for(&texts.device, data, bytes);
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
		(void)smlm_messages_hear_for(&texts.device, smlm_radio_message_vectors[i].data,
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

static void
send_texts(uint64_t now)
{
	const smlm_message_going_t *next;

	while (turns > 0 && turn_at <= now)
		say_turn();
	while ((next = smlm_messages_next(&texts.device)) != NULL) {
		if (sent_at == 0)
			sent_at = moment + SMLM_BLUETOOTH_MESSAGE_SPREAD_MS;
		if (sent_at > now)
			break;
		moment = sent_at;
		sent_at = 0;
		other_board_hears(&next->message);
		smlm_messages_done(&texts.device);
	}
	moment = now;
}

/*
 * A block of the program's has left 10 ticks behind the one before it, or behind the last
 * reading of the clock.
 */
static void
send_blocks(uint64_t now)
{
	static uint64_t last;
	const smlm_message_going_t *next;

	while ((next = smlm_messages_next(&voices.device)) != NULL) {
		if (block_sent_at == 0)
			block_sent_at = last + SMLM_BLUETOOTH_VOICE_PACE_MS;
		if (block_sent_at > now)
			break;
		last = block_sent_at;
		block_sent_at = 0;
		runner_voice_hears(&next->message, last);
		smlm_messages_done(&voices.device);
	}
	last = now;
}

void
runner_radio_until(uint64_t now)
{
	send_texts(now);
	send_blocks(now);
	runner_voice_until(now);
}

/* ---- the devices ---- */

static uint64_t
open_lent(radio_t *radio, uint32_t operation, smlm_lent_t *lent)
{
	const uint64_t answer = radio->scopes[operation].open(radio, 0, 0, 0, lent);

	runner_print_opening(&radio->holder, operation, answer, lent);
	return (answer);
}

static uint64_t
open_send(void *state, uint32_t first, uint32_t second, uint32_t third, smlm_lent_t *lent)
{
	radio_t *radio = state;
	const uint64_t answer = open_lent(radio, radio->send, lent);

	(void)first;
	(void)second;
	(void)third;
	radio->room = lent->room;
	return (answer);
}

static void
close_send(void *state, uint32_t count)
{
	radio_t *radio = state;

	runner_print_act(&radio->holder, "closed", radio->send);
	runner_print_bytes("sent", radio->room, count);
	radio->scopes[radio->send].close(state, count);
}

static void
discard_send(void *state)
{
	radio_t *radio = state;

	runner_print_act(&radio->holder, "closed", radio->send);
	puts(" nothing");
	radio->scopes[radio->send].discard(state);
}

static uint64_t
open_take(void *state, uint32_t first, uint32_t second, uint32_t third, smlm_lent_t *lent)
{
	radio_t *radio = state;

	(void)first;
	(void)second;
	(void)third;
	return (open_lent(radio, radio->take, lent));
}

static void
close_take(void *state, uint32_t count)
{
	radio_t *radio = state;

	runner_print_act(&radio->holder, "closed", radio->take);
	puts(" whole");
	radio->scopes[radio->take].close(state, count);
}

static uint64_t
drop_voice(void *state, uint32_t its_number, uint32_t second, uint32_t third)
{
	const radio_t *radio = state;

	runner_print_act(&radio->holder, "called", SMLM_KINDS_OPERATION_Packet_voice_dropVoice);
	printf(" %" PRIu32 " =\n", its_number);
	return (smlm_voice_messages_calls[SMLM_KINDS_OPERATION_Packet_voice_dropVoice](state,
	    its_number, second, third));
}

static void
reset(void *state, uint32_t end)
{
	const radio_t *radio = state;

	printf("%" PRIu32 " 0 left %" PRIu32 " drain\n", radio->holder.slot, radio->holder.place);
	smlm_messages_reset(state, end);
}

static const smlm_scope_t scopes[SMLM_KINDS_OPERATIONS_Packet_messages] = {
	[SMLM_KINDS_OPERATION_Packet_messages_send] = {
	    .open = open_send, .close = close_send, .discard = discard_send },
	[SMLM_KINDS_OPERATION_Packet_messages_take] = { .open = open_take, .close = close_take }
};
static smlm_device_call_t *const voice_calls[SMLM_KINDS_OPERATIONS_Packet_voice] = {
	[SMLM_KINDS_OPERATION_Packet_voice_dropVoice] = drop_voice
};
static const smlm_scope_t voice_scopes[SMLM_KINDS_OPERATIONS_Packet_voice] = {
	[SMLM_KINDS_OPERATION_Packet_voice_sendBlock] = {
	    .open = open_send, .close = close_send, .discard = discard_send },
	[SMLM_KINDS_OPERATION_Packet_voice_takeBlock] = { .open = open_take, .close = close_take }
};

void
runner_radio_of(const runner_device_state_t *held, bool is_voice, smlm_device_t *device)
{
	radio_t *radio = is_voice ? &voices : &texts;

	radio->holder = *held;
	smlm_messages_configure(&radio->device, device->ready, RUNNER_RADIO_GROUP, is_voice);
	device->calls = is_voice ? voice_calls : smlm_messages_calls;
	device->scopes = is_voice ? voice_scopes : scopes;
	device->reset = reset;
	device->state = radio;
	if (is_voice)
		runner_voice_begin(&radio->device);
}
