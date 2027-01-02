/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* fuzz_radio_message.h. */

#include <stdlib.h>
#include <string.h>

#include "bluetooth_port.h"
#include "fuzz_radio_message.h"
#include "messages_device.h"

/* What was heard as new, in the order of the air, and the numbers that are no more. */
typedef struct model {
	bool		is_voice;
	struct {
		uint8_t		data[SMLM_BLUETOOTH_MESSAGE_BYTES];
		uint32_t	bytes;
	} waiting[SMLM_BLUETOOTH_MESSAGES_IN];
	uint32_t	count;
	uint32_t	numbers[SMLM_BLUETOOTH_MESSAGES_REMEMBERED];	/* the newest first */
	uint32_t	number_count;
} model_t;

/* ---- the port, of one thread ---- */

void
smlm_bluetooth_lock(void)
{
}

void
smlm_bluetooth_unlock(void)
{
}

void
smlm_bluetooth_wake(void)
{
}

void
smlm_bluetooth_ring(void)
{
}

/* ---- the promises ---- */

static void
require(bool holds)
{
	if (!holds)
		abort();
}

static void
must_lay(const smlm_message_t *message, const uint8_t *data, uint32_t bytes)
{
	uint8_t again[SMLM_BLUETOOTH_MESSAGE_BYTES];

	require(smlm_message_lay(message, again) == bytes);
	require(memcmp(again, data, bytes) == 0);
}

static bool
is_known(const model_t *model, uint32_t number)
{
	for (uint32_t i = 0; i < model->number_count; i++) {
		if (model->numbers[i] == number)
			return (true);
	}
	return (false);
}

static smlm_message_fate_t
expected(const model_t *model, const smlm_message_header_t *header)
{
	if ((header->form == SMLM_BLUETOOTH_MESSAGE_FORM_VOICE) != model->is_voice)
		return (SMLM_MESSAGE_NONE);
	if (header->group != SMLM_FUZZ_RADIO_MESSAGE_GROUP)
		return (SMLM_MESSAGE_OTHER_GROUP);
	if (is_known(model, header->number))
		return (SMLM_MESSAGE_REPEAT);
	return (model->count == SMLM_BLUETOOTH_MESSAGES_IN ? SMLM_MESSAGE_NO_ROOM :
	    SMLM_MESSAGE_NEW);
}

static void
note_number(model_t *model, uint32_t number)
{
	memmove(&model->numbers[1], &model->numbers[0],
	    sizeof(model->numbers) - sizeof(model->numbers[0]));
	model->numbers[0] = number;
	if (model->number_count < SMLM_BLUETOOTH_MESSAGES_REMEMBERED)
		model->number_count++;
}

static void
note(model_t *model, uint32_t number, const uint8_t *data, uint32_t bytes)
{
	if (!model->is_voice)
		note_number(model, number);
	memcpy(model->waiting[model->count].data, data, bytes);
	model->waiting[model->count++].bytes = bytes;
}

static void
drop_first(model_t *model)
{
	model->count--;
	memmove(&model->waiting[0], &model->waiting[1],
	    model->count * sizeof(model->waiting[0]));
}

static uint32_t
first_number(const model_t *model)
{
	smlm_message_header_t header = { 0 };

	require(smlm_message_read(model->waiting[0].data, model->waiting[0].bytes, &header));
	return (header.number);
}

static void
hear(smlm_messages_device_t *messages, model_t *model, const uint8_t *data, uint32_t bytes)
{
	smlm_message_t message = { 0 };
	smlm_message_fate_t fate = SMLM_MESSAGE_NONE;

	if (smlm_message_read(data, bytes, &message.header)) {
		memcpy(message.content, &data[SMLM_BLUETOOTH_MESSAGE_CONTENT_AT],
		    message.header.content_bytes);
		must_lay(&message, data, bytes);
		fate = expected(model, &message.header);
	}
	require(smlm_messages_hear_for(messages, data, bytes) == fate);
	if (fate == SMLM_MESSAGE_NEW)
		note(model, message.header.number, data, bytes);
}

/*
 * Takes the oldest, and has the voice over whose block has an odd number of bytes.  What a
 * program is lent is the end of the header, the form last, and the content as it came.
 */
static void
take(smlm_messages_device_t *messages, model_t *model)
{
	const uint32_t head_bytes = model->is_voice ? 8 : 1;
	const uint8_t *data = model->waiting[0].data;
	uint32_t number;
	smlm_lent_t lent;

	while (model->is_voice && model->count > 0 && is_known(model, first_number(model)))
		drop_first(model);
	require(smlm_messages_lend_oldest(messages, &lent) == (model->count > 0));
	if (model->count == 0)
		return;
	number = first_number(model);
	require(lent.length == model->waiting[0].bytes -
	    SMLM_BLUETOOTH_MESSAGE_CONTENT_AT + head_bytes);
	require(lent.bytes[head_bytes - 1] == data[SMLM_BLUETOOTH_MESSAGE_HEADER_AT]);
	require(memcmp(&lent.bytes[head_bytes], &data[SMLM_BLUETOOTH_MESSAGE_CONTENT_AT],
	    lent.length - head_bytes) == 0);
	if (model->is_voice)
		require(memcmp(&lent.bytes[0], &number, sizeof(number)) == 0);
	smlm_messages_taken(messages, 0);
	drop_first(model);
	if (model->is_voice && lent.length % 2 == 1) {
		(void)smlm_voice_messages_calls[SMLM_KINDS_OPERATION_Packet_voice_dropVoice](
		    messages, number, 0, 0);
		if (!is_known(model, number))
			note_number(model, number);
	}
}

static void
play(const uint8_t *data, size_t size, bool is_voice)
{
	smlm_ready_t ready = { 0 };
	smlm_messages_device_t messages;
	model_t model = { .is_voice = is_voice };

	smlm_messages_configure(&messages, &ready, SMLM_FUZZ_RADIO_MESSAGE_GROUP, is_voice);
	while (size > 0) {
		size_t bytes = *data++;
		uint8_t *packet;

		size--;
		if (bytes == 0) {
			take(&messages, &model);
			continue;
		}
		if (bytes > size)
			bytes = size;
		/* A copy of its own, so that a read past its end is found. */
		packet = malloc(bytes == 0 ? 1 : bytes);
		require(packet != NULL);
		memcpy(packet, data, bytes);
		hear(&messages, &model, packet, (uint32_t)bytes);
		free(packet);
		data += bytes;
		size -= bytes;
	}
}

void
smlm_fuzz_radio_message(const uint8_t *data, size_t size)
{
	play(data, size, false);
	play(data, size, true);
}

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_fuzz_radio_message(data, size);
	return (0);
}
