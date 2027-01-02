/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The devices of the kinds Packet.messages and Packet.voice: messages_device.h. */

#include "messages_device.h"

#include "bluetooth_port.h"

void
smlm_messages_configure(smlm_messages_device_t *m, smlm_ready_t *ready, uint8_t group,
    bool is_voice)
{
	__builtin_memset(m, 0, sizeof(*m));
	m->ready = ready;
	m->group = group;
	m->heard.is_voice = is_voice;
}

/* Tells the program to try again. */
static void
signal(const smlm_messages_device_t *m)
{
	smlm_device_ready(m->ready);
	smlm_bluetooth_ring();
}

/* ---- the engine's thread ---- */

/*
 * The driver's thread is done with messages from the first one on, so the place behind the
 * last is the same one for as long as it is lent.
 */
static smlm_message_going_t *
free_room(smlm_messages_device_t *m)
{
	return (&m->going[(m->first + m->count) % SMLM_BLUETOOTH_MESSAGES_OUT]);
}

bool
smlm_messages_lend_room(smlm_messages_device_t *m, smlm_lent_t *lent)
{
	smlm_message_going_t *room;
	bool full;

	if (m->lent)
		return (false);
	smlm_bluetooth_lock();
	full = m->count == SMLM_BLUETOOTH_MESSAGES_OUT;
	m->send_refused = m->send_refused || full;
	room = free_room(m);
	smlm_bluetooth_unlock();
	if (full)
		return (false);
	m->lent = true;
	*lent = (smlm_lent_t){
	    .room = smlm_message_said(&room->message, m->heard.is_voice),
	    .length = smlm_message_head_bytes(m->heard.is_voice) +
		SMLM_BLUETOOTH_MESSAGE_CONTENT_BYTES };
	return (true);
}

/* A program that wrote less than a header has written no form either. */
static void
accept(smlm_messages_device_t *m, uint32_t count, bool once)
{
	const bool is_voice = m->heard.is_voice;
	const uint32_t head_bytes = smlm_message_head_bytes(is_voice);
	smlm_message_going_t *room;
	smlm_message_header_t *header;

	m->lent = false;
	smlm_bluetooth_lock();
	room = free_room(m);
	smlm_bluetooth_unlock();
	header = &room->message.header;
	if (!is_voice) {
		header->part = 0;
		header->parts = 1;
	}
#ifndef SMLM_MESSAGES_SEED_VOICE_AS_WRITTEN
	/* Seeded fault: without this, a board sends a block that no other would take. */
	if (count < head_bytes || smlm_message_form_is_voice(header->form) != is_voice ||
	    !smlm_message_form_has(header->form, header->part, header->parts,
	    count - head_bytes))
		return;
#endif
	header->content_bytes = count - head_bytes;
	header->group = m->group;
	room->once = once || is_voice;
	smlm_bluetooth_lock();
	m->count++;
	smlm_bluetooth_unlock();
	smlm_bluetooth_wake();
}

void
smlm_messages_accept(void *state, uint32_t count)
{
	accept(state, count, false);
}

void
smlm_messages_accept_once(void *state, uint32_t count)
{
	accept(state, count, true);
}

void
smlm_messages_discard(void *state)
{
	smlm_messages_device_t *m = state;

	m->lent = false;
}

bool
smlm_messages_lend_oldest(smlm_messages_device_t *m, smlm_lent_t *lent)
{
	smlm_message_t *oldest;

	if (m->lent)
		return (false);
	smlm_bluetooth_lock();
	oldest = smlm_messages_oldest_heard(&m->heard);
	smlm_bluetooth_unlock();
	if (oldest == NULL)
		return (false);
	m->lent = true;
	*lent = (smlm_lent_t){ .bytes = smlm_message_said(oldest, m->heard.is_voice),
	    .length = smlm_message_head_bytes(m->heard.is_voice) +
		oldest->header.content_bytes };
	return (true);
}

void
smlm_messages_taken(void *state, uint32_t count)
{
	smlm_messages_device_t *m = state;
	bool more;

	(void)count;
	m->lent = false;
	smlm_bluetooth_lock();
	smlm_messages_drop_heard(&m->heard);
	more = m->heard.count > 0;
	smlm_bluetooth_unlock();
	if (more)
		signal(m);
}

void
smlm_messages_reset(void *state, uint32_t end)
{
	smlm_messages_device_t *m = state;

	(void)end;
	m->lent = false;
#ifndef SMLM_MESSAGES_SEED_RESET_KEEPS
	/* Seeded fault: without this, the next holder takes what the last one heard. */
	smlm_bluetooth_lock();
	smlm_messages_forget_heard(&m->heard);
	m->send_refused = false;
	smlm_bluetooth_unlock();
#endif
}

/* ---- the radio stack ---- */

smlm_message_fate_t
smlm_messages_hear_for(smlm_messages_device_t *m, const uint8_t *data, uint32_t bytes)
{
	smlm_message_fate_t fate;

	smlm_bluetooth_lock();
	fate = smlm_messages_hear(&m->heard, m->group, data, bytes);
	smlm_bluetooth_unlock();
#ifndef SMLM_MESSAGES_SEED_REPEAT_WAKES
	if (fate == SMLM_MESSAGE_NEW)
#else
	/* Seeded fault: whatever is heard of the group wakes the program. */
	if (fate == SMLM_MESSAGE_NEW || fate == SMLM_MESSAGE_REPEAT)
#endif
		signal(m);
	return (fate);
}

/* ---- the driver's thread ---- */

smlm_message_going_t *
smlm_messages_next(smlm_messages_device_t *m)
{
	smlm_message_going_t *next;

	smlm_bluetooth_lock();
	next = m->count == 0 ? NULL : &m->going[m->first];
	smlm_bluetooth_unlock();
	return (next);
}

void
smlm_messages_done(smlm_messages_device_t *m)
{
	bool owed;

	smlm_bluetooth_lock();
	m->first = (m->first + 1) % SMLM_BLUETOOTH_MESSAGES_OUT;
	m->count--;
	owed = m->send_refused;
	m->send_refused = false;
	smlm_bluetooth_unlock();
	if (owed)
		signal(m);
}

/* ---- the kinds ---- */

const smlm_range_t smlm_messages_admits[] = {
	[SMLM_KINDS_PARAMETER_Packet_messages_group] = {
	    SMLM_KINDS_LEAST_Packet_messages_group,
	    SMLM_KINDS_GREATEST_Packet_messages_group }
};
const uint8_t smlm_messages_ends[] = { SMLM_KINDS_END_Packet_messages_drain };

static_assert(SMLM_KINDS_GREATEST_Packet_messages_group <= UINT8_MAX);

/* No operation has an argument. */
static uint64_t
open_message(void *state, uint32_t first, uint32_t second, uint32_t third, smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_messages_lend_room(state, lent) ? 0 :
	    SMLM_KINDS_ERROR_Packet_messages_send_Busy);
}

static uint64_t
open_oldest(void *state, uint32_t first, uint32_t second, uint32_t third, smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (smlm_messages_lend_oldest(state, lent) ? 0 :
	    SMLM_KINDS_ERROR_Packet_messages_take_Empty);
}

/* Both operations lend. */
smlm_kinds_calls_Packet_messages_t smlm_messages_calls = {
	[SMLM_KINDS_OPERATION_Packet_messages_send] = NULL,
	[SMLM_KINDS_OPERATION_Packet_messages_take] = NULL
};

smlm_kinds_scopes_Packet_messages_t smlm_messages_scopes = {
	[SMLM_KINDS_OPERATION_Packet_messages_send] = {
	    .open = open_message, .close = smlm_messages_accept,
	    .discard = smlm_messages_discard },
	[SMLM_KINDS_OPERATION_Packet_messages_take] = {
	    .open = open_oldest, .close = smlm_messages_taken }
};

/* A voice has the scopes of a message, with the same answers, and one call more. */
static_assert(SMLM_KINDS_ERROR_Packet_voice_sendBlock_Busy ==
    SMLM_KINDS_ERROR_Packet_messages_send_Busy);
static_assert(SMLM_KINDS_ERROR_Packet_voice_takeBlock_Empty ==
    SMLM_KINDS_ERROR_Packet_messages_take_Empty);

const smlm_range_t smlm_voice_messages_admits[] = {
	[SMLM_KINDS_PARAMETER_Packet_voice_group] = {
	    SMLM_KINDS_LEAST_Packet_voice_group, SMLM_KINDS_GREATEST_Packet_voice_group }
};
const uint8_t smlm_voice_messages_ends[] = { SMLM_KINDS_END_Packet_voice_drain };

static_assert(SMLM_KINDS_GREATEST_Packet_voice_group <= UINT8_MAX);

static uint64_t
drop_voice(void *state, uint32_t number, uint32_t second, uint32_t third)
{
	smlm_messages_device_t *m = state;

	(void)second;
	(void)third;
	smlm_bluetooth_lock();
	smlm_messages_end_voice(&m->heard, number);
	smlm_bluetooth_unlock();
	return (0);
}

smlm_kinds_calls_Packet_voice_t smlm_voice_messages_calls = {
	[SMLM_KINDS_OPERATION_Packet_voice_dropVoice] = drop_voice
};

smlm_kinds_scopes_Packet_voice_t smlm_voice_messages_scopes = {
	[SMLM_KINDS_OPERATION_Packet_voice_sendBlock] = {
	    .open = open_message, .close = smlm_messages_accept,
	    .discard = smlm_messages_discard },
	[SMLM_KINDS_OPERATION_Packet_voice_takeBlock] = {
	    .open = open_oldest, .close = smlm_messages_taken }
};
