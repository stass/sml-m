/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The voices of the runners' other board: runner_voice.h. */

#include "runner_voice.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "runner_radio.h"

enum {
	PACKETS_MOST = 2 * 255,		/* of a voice that is said twice */
	ORDERS_MOST = 32,
	ORDER_BYTES = 15,
	FIRST_NUMBER = 5000		/* far from the strangers' */
};

static smlm_messages_device_t	*to;

/* The last voice that was heard, and how far the board is with saying it again. */
static struct {
	smlm_message_t	blocks[PACKETS_MOST];
	uint32_t	count, said;
	uint32_t	number;
	uint64_t	last_at;	/* when the last block came or was said */
	bool		answers;
} parrot;

/* Packets of a stranger's that are still to come. */
typedef struct order {
	uint64_t	at;
	uint32_t	number;
	uint32_t	step, count, bytes;
	uint8_t		part, parts, parts_up, number_up;
} order_t;
static order_t	orders[ORDERS_MOST];
static uint32_t	order_count;

void
runner_voice_begin(smlm_messages_device_t *device)
{
	to = device;
	memset(&parrot, 0, sizeof(parrot));
	parrot.number = FIRST_NUMBER;
	order_count = 0;
}

static uint32_t
number_at(const uint8_t *bytes, uint32_t count)
{
	uint32_t value = 0;

	for (uint32_t i = 0; i < count; i++)
		value |= (uint32_t)bytes[i] << (8 * i);
	return (value);
}

/* An order that the board does not understand is a mistake of the test's. */
static void
take_order(const smlm_message_t *block, uint64_t now)
{
	const uint8_t *c = block->content;

	if (block->header.content_bytes != ORDER_BYTES || order_count == ORDERS_MOST ||
	    c[12] > SMLM_BLUETOOTH_MESSAGE_CONTENT_BYTES || number_at(&c[8], 2) == 0)
		abort();
	orders[order_count++] = (order_t){ .at = now + number_at(&c[0], 2),
	    .number = number_at(&c[2], 4), .step = number_at(&c[6], 2),
	    .count = number_at(&c[8], 2), .part = c[10], .parts = c[11],
	    .bytes = c[12], .parts_up = c[13], .number_up = c[14] };
}

void
runner_voice_hears(const smlm_message_t *block, uint64_t now)
{
	if (block->header.number == 0) {
		take_order(block, now);
		return;
	}
	if (parrot.answers || parrot.blocks[0].header.number != block->header.number)
		parrot.count = parrot.said = 0;
	parrot.answers = false;
	parrot.last_at = now;
	if (parrot.count < PACKETS_MOST)
		parrot.blocks[parrot.count++] = *block;
}

static void
say(const smlm_message_t *message)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	(void)smlm_messages_hear_for(to, data, smlm_message_lay(message, data));
}

static void
say_again(void)
{
	smlm_message_t block = parrot.blocks[parrot.said];
	const bool is_second = parrot.said >= parrot.count / 2;

	if (parrot.said++ == 0)
		parrot.number++;
	block.header.number = parrot.number;
	if (is_second ? block.header.part % 5 != 4 : block.header.part % 3 != 2)
		say(&block);
	if (parrot.said == parrot.count) {
		parrot.answers = false;
		parrot.count = parrot.said = 0;
	}
}

static void
say_order(order_t *order)
{
	smlm_message_t message = { .header = { .number = order->number,
	    .content_bytes = order->bytes, .group = RUNNER_RADIO_GROUP,
	    .part = order->part, .parts = order->parts,
	    .form = SMLM_BLUETOOTH_MESSAGE_FORM_VOICE } };

	memset(message.content, order->part, order->bytes);
	say(&message);
	order->at += order->step;
	order->number += order->number_up;
	order->part = (uint8_t)(order->part + order->parts_up);
	if (--order->count == 0)
		*order = orders[--order_count];
}

static order_t *
next_order(uint64_t now)
{
	order_t *next = NULL;

	for (uint32_t i = 0; i < order_count; i++) {
		if (orders[i].at <= now && (next == NULL || orders[i].at < next->at))
			next = &orders[i];
	}
	return (next);
}

void
runner_voice_until(uint64_t now)
{
	order_t *order;

	while ((order = next_order(now)) != NULL)
		say_order(order);
	if (parrot.count > 0 && !parrot.answers &&
	    now >= parrot.last_at + SMLM_BLUETOOTH_VOICE_HELD_MS) {
		parrot.answers = true;
		parrot.last_at += SMLM_BLUETOOTH_VOICE_HELD_MS;
	}
	while (parrot.answers && parrot.last_at + SMLM_BLUETOOTH_VOICE_PACE_MS <= now) {
		parrot.last_at += SMLM_BLUETOOTH_VOICE_PACE_MS;
		say_again();
	}
}
