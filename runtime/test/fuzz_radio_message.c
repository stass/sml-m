/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* fuzz_radio_message.h. */

#include <stdlib.h>
#include <string.h>

#include "fuzz_radio_message.h"
#include "messages.h"

/* What was heard as new, in the order of the air. */
typedef struct model {
	struct {
		uint8_t		data[SMLM_BLUETOOTH_MESSAGE_BYTES];
		uint32_t	bytes;
	} waiting[SMLM_BLUETOOTH_MESSAGES_IN];
	uint32_t	count;
	uint32_t	numbers[SMLM_BLUETOOTH_MESSAGES_REMEMBERED];	/* the newest first */
	uint32_t	number_count;
} model_t;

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

static smlm_message_fate_t
expected(const model_t *model, const smlm_message_header_t *header)
{
	if (header->group != SMLM_FUZZ_RADIO_MESSAGE_GROUP)
		return (SMLM_MESSAGE_OTHER_GROUP);
	for (uint32_t i = 0; i < model->number_count; i++) {
		if (model->numbers[i] == header->number)
			return (SMLM_MESSAGE_REPEAT);
	}
	return (model->count == SMLM_BLUETOOTH_MESSAGES_IN ? SMLM_MESSAGE_NO_ROOM :
	    SMLM_MESSAGE_NEW);
}

static void
note(model_t *model, uint32_t number, const uint8_t *data, uint32_t bytes)
{
	memmove(&model->numbers[1], &model->numbers[0],
	    sizeof(model->numbers) - sizeof(model->numbers[0]));
	model->numbers[0] = number;
	if (model->number_count < SMLM_BLUETOOTH_MESSAGES_REMEMBERED)
		model->number_count++;
	memcpy(model->waiting[model->count].data, data, bytes);
	model->waiting[model->count++].bytes = bytes;
}

static void
hear(smlm_messages_heard_t *heard, model_t *model, const uint8_t *data, uint32_t bytes)
{
	smlm_message_t message = { 0 };
	smlm_message_fate_t fate = SMLM_MESSAGE_NONE;

	if (smlm_message_read(data, bytes, &message.header)) {
		memcpy(message.content, &data[SMLM_BLUETOOTH_MESSAGE_CONTENT_AT],
		    message.header.content_bytes);
		must_lay(&message, data, bytes);
		fate = expected(model, &message.header);
	}
	require(smlm_messages_hear(heard, SMLM_FUZZ_RADIO_MESSAGE_GROUP, data, bytes) ==
	    fate);
	if (fate == SMLM_MESSAGE_NEW)
		note(model, message.header.number, data, bytes);
}

static void
take(smlm_messages_heard_t *heard, model_t *model)
{
	smlm_message_t message;

	require(smlm_messages_take_heard(heard, &message) == (model->count > 0));
	if (model->count == 0)
		return;
	must_lay(&message, model->waiting[0].data, model->waiting[0].bytes);
	model->count--;
	memmove(&model->waiting[0], &model->waiting[1],
	    model->count * sizeof(model->waiting[0]));
}

void
smlm_fuzz_radio_message(const uint8_t *data, size_t size)
{
	smlm_messages_heard_t heard = { 0 };
	model_t model = { 0 };

	while (size > 0) {
		size_t bytes = *data++;
		uint8_t *packet;

		size--;
		if (bytes == 0) {
			take(&heard, &model);
			continue;
		}
		if (bytes > size)
			bytes = size;
		/* A copy of its own, so that a read past its end is found. */
		packet = malloc(bytes == 0 ? 1 : bytes);
		require(packet != NULL);
		memcpy(packet, data, bytes);
		hear(&heard, &model, packet, (uint32_t)bytes);
		free(packet);
		data += bytes;
		size -= bytes;
	}
}

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_fuzz_radio_message(data, size);
	return (0);
}
