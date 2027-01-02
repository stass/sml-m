/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio of a drawn board: air.h. */

#include "air.h"
#include "bluetooth_port.h"
#include "page_time.h"
#include "parrot.h"

enum {
	TEXTS, VOICES, DEVICES,
	US_PER_MS = 1000,
	/* So that a text comes back behind the press that sent it. */
	PAUSE_MS = 500,
	/* Far from the numbers that a program draws for its first messages. */
	FIRST_NUMBER = 5000,
	/* More than can come before the first of them is answered, as each takes its time. */
	ANSWERS = PAUSE_MS / SMLM_BLUETOOTH_MESSAGE_SPREAD_MS + 2
};
static_assert(PAUSE_MS > SMLM_BLUETOOTH_VOICE_HELD_MS);

smlm_ready_t smlm_page_messages_ready;
smlm_ready_t smlm_page_voices_ready;

static struct {
	smlm_messages_device_t	*device;	/* or null */
	uint64_t		sent_at;	/* when its message on the way has left, or 0 */
} air[DEVICES];

/* What the other board does, and when it will have spoken. */
static smlm_page_other_t does;
static uint64_t quiet_at;

/*
 * What it has yet to say.  Every board's module asks what it does, and one without a radio has
 * no room for this: so the three are objects of their own.
 */
static smlm_page_parrot_t voices;
static struct {
	smlm_message_t	message[ANSWERS];	/* the oldest first */
	uint64_t	due[ANSWERS];
	uint32_t	count;
	uint32_t	number;			/* of its own last text */
} texts;

/* ---- what the devices ask of a port ---- */

void
smlm_bluetooth_lock(void)
{
}

void
smlm_bluetooth_unlock(void)
{
}

void
smlm_bluetooth_ring(void)
{
}

/* The next message of the device leaves behind this moment. */
static void
send_from(uint32_t which, uint64_t moment)
{
	const uint32_t takes = which == TEXTS ? SMLM_BLUETOOTH_MESSAGE_SPREAD_MS :
	    SMLM_BLUETOOTH_VOICE_PACE_MS;

	air[which].sent_at = smlm_messages_next(air[which].device) == NULL ? 0 :
	    moment + takes * US_PER_MS;
	if (air[which].sent_at != 0)
		does = SMLM_PAGE_OTHER_HEARS;
}

void
smlm_bluetooth_wake(void)
{
	for (uint32_t i = 0; i < DEVICES; i++)
		if (air[i].device != NULL && air[i].sent_at == 0)
			send_from(i, smlm_page_now());
}

/* ---- the air ---- */

/* A text is a whole message, so each is answered for itself. */
static void
hear_text(const smlm_message_t *text, uint64_t moment)
{
	if (texts.count == ANSWERS)
		return;
	texts.message[texts.count] = *text;
	texts.due[texts.count++] = moment + PAUSE_MS * US_PER_MS;
}

static void
say(uint32_t which, const smlm_message_t *message, uint64_t now)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	does = SMLM_PAGE_OTHER_SPEAKS;
	quiet_at = now + SMLM_BLUETOOTH_MESSAGE_SPREAD_MS * US_PER_MS;
	(void)smlm_messages_hear_for(air[which].device, data, smlm_message_lay(message, data));
}

static void
answer_texts(uint64_t now)
{
	while (texts.count > 0 && texts.due[0] <= now) {
		texts.message[0].header.number = ++texts.number;
		say(TEXTS, &texts.message[0], now);
		texts.count--;
		__builtin_memmove(&texts.message[0], &texts.message[1],
		    texts.count * sizeof(texts.message[0]));
		__builtin_memmove(&texts.due[0], &texts.due[1],
		    texts.count * sizeof(texts.due[0]));
	}
}

static void
send(uint32_t which, uint64_t now)
{
	while (air[which].sent_at != 0 && air[which].sent_at <= now) {
		const uint64_t moment = air[which].sent_at;
		const smlm_message_t *sent = &smlm_messages_next(air[which].device)->message;

		if (which == TEXTS) {
			answer_texts(moment);
			hear_text(sent, moment);
		} else
			smlm_page_parrot_hears(&voices, sent, moment / US_PER_MS);
		smlm_messages_done(air[which].device);
		send_from(which, moment);
	}
}

static void
serve(uint64_t now)
{
	smlm_message_t said;

	for (uint32_t i = 0; i < DEVICES; i++)
		send(i, now);
	answer_texts(now);
	while (smlm_page_parrot_says(&voices, now / US_PER_MS, &said))
		say(VOICES, &said, now);
	if (does == SMLM_PAGE_OTHER_SPEAKS && quiet_at <= now)
		does = SMLM_PAGE_OTHER_SILENT;
}

static uint64_t
earlier(uint64_t one, uint64_t other)
{
	return (one < other ? one : other);
}

static uint64_t
due(void)
{
	const uint64_t answer = smlm_page_parrot_due(&voices);
	uint64_t first = answer == UINT64_MAX ? SMLM_NEVER : answer * US_PER_MS;

	for (uint32_t i = 0; i < DEVICES; i++)
		if (air[i].sent_at != 0)
			first = earlier(first, air[i].sent_at);
	if (texts.count > 0)
		first = earlier(first, texts.due[0]);
	if (does == SMLM_PAGE_OTHER_SPEAKS)
		first = earlier(first, quiet_at);
	return (first);
}

static void
end(void)
{
	__builtin_memset(air, 0, sizeof(air));
	does = SMLM_PAGE_OTHER_SILENT;
	texts.count = 0;
	texts.number = FIRST_NUMBER;
	smlm_page_parrot_begin(&voices, PAUSE_MS, FIRST_NUMBER);
}

const smlm_page_clockwork_t smlm_page_air_clockwork = {
	.serve = serve, .due = due, .end = end
};

smlm_page_other_t
smlm_page_air_other(void)
{
	return (does);
}

/* ---- the entries ---- */

static void
hold(uint32_t which, smlm_messages_device_t *place, smlm_ready_t *ready, uint8_t group)
{
	smlm_messages_configure(place, ready, group, which == VOICES);
	air[which].device = place;
}

void
smlm_page_messages_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)state;
	(void)strings;
	(void)end;
	hold(TEXTS, storage, ready,
	    (uint8_t)parameters[SMLM_KINDS_PARAMETER_Packet_messages_group]);
}

void
smlm_page_voices_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)state;
	(void)strings;
	(void)end;
	hold(VOICES, storage, ready,
	    (uint8_t)parameters[SMLM_KINDS_PARAMETER_Packet_voice_group]);
}
