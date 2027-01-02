/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Messages between boards in the radio driver: board_messages.h. */

#include <stdatomic.h>

#include "bluetooth_port.h"
#include "board_messages.h"

/*
 * The places that have the texts and the voices, or null, and how the radio is to listen:
 * the engine's thread writes both before the driver's thread starts, and that one forgets
 * the places at its end.
 */
enum { TEXTS, VOICES, PLACES };
static smlm_messages_device_t *held[PLACES];
static struct {
	uint16_t	interval, window;	/* under the lock */
	bool		is_bounded;
} wanted;
static smlm_messages_counts_t counts;		/* under the lock */

smlm_ready_t smlm_messages_ready;
smlm_ready_t smlm_voice_messages_ready;

/* A start takes a few ms, and a phone's or a stranger's packet holds it up for a few. */
enum { TOLD_WITHIN_MS = 100 };

/* Each order to the radio is a row of the LEDs behind the last one, and more. */
enum { APART_MS = 4 };

/*
 * How far the driver's thread is with the message whose turn it is: none was begun while it
 * has no deadline, by which the radio has to take the next step of it.
 */
static struct {
	uint64_t	deadline;
	uint32_t	place;
	bool		hidden;		/* Zephyr has an address for it, */
	bool		laid;		/* and its data, */
	uint64_t	began;		/* which it took then */
	uint32_t	starts, untold;	/* and those whose end was not told */
	uint64_t	told_by;	/* the latest moment for that of the last one */
	uint64_t	next;		/* the moment of the next order, if it has one */
} sending;

/* As many blocks as a message has in its two rounds: who sends more makes no others wait. */
enum { TURN_BLOCKS = 2 * UINT8_MAX };

/*
 * The voice that the sender is with, block after block, so that no text comes between: it is
 * over when a block of another one comes, behind so many of its own, or with the moment here
 * while none is there.
 */
static struct {
	bool		has_turn;
	bool		had_turn;	/* the last, so a text that waits has the next */
	bool		refused;	/* for too long: what still comes of it is given up */
	uint32_t	number;
	uint32_t	blocks;		/* that had their turn */
	uint64_t	over;
	uint64_t	pace;		/* when the part of time of its last block began */
} voice;

/* A start that Zephyr has not told the end of.  Its thread clears it. */
static atomic_bool on_air;

/* How the receiver is on, and when to try again what Zephyr refused of it. */
static struct {
	uint16_t	interval, window;
	uint64_t	again;
} listening;

/* ---- the engine's thread ---- */

void
smlm_messages_hold(smlm_messages_device_t *place, smlm_ready_t *ready, uint8_t group,
    bool is_voice)
{
	smlm_messages_configure(place, ready, group, is_voice);
	wanted.interval = wanted.window = SMLM_BLUETOOTH_LISTEN_INTERVAL;
	wanted.is_bounded = true;
	__builtin_memset(&counts, 0, sizeof(counts));
	held[is_voice ? VOICES : TEXTS] = place;
}

void
smlm_board_messages_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)state;
	(void)strings;
	(void)end;
	smlm_messages_hold(storage, ready,
	    (uint8_t)parameters[SMLM_KINDS_PARAMETER_Packet_messages_group], false);
}

void
smlm_board_voice_messages_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)state;
	(void)strings;
	(void)end;
	smlm_messages_hold(storage, ready,
	    (uint8_t)parameters[SMLM_KINDS_PARAMETER_Packet_voice_group], true);
}

void
smlm_messages_listen(uint16_t interval, uint16_t window, bool is_bounded)
{
	smlm_bluetooth_lock();
	wanted.is_bounded = is_bounded;
	wanted.interval = interval;
	wanted.window = window;
	smlm_bluetooth_unlock();
	smlm_bluetooth_wake();
}

smlm_messages_counts_t
smlm_messages_count(void)
{
	smlm_messages_counts_t now;

	smlm_bluetooth_lock();
	now = counts;
	smlm_bluetooth_unlock();
	return (now);
}

static void
add_to(uint32_t *count, uint32_t more)
{
	smlm_bluetooth_lock();
	*count += more;
	smlm_bluetooth_unlock();
}

/* ---- Zephyr's thread ---- */

/* Each form is one place's, and the other finds no message in it. */
void
smlm_zephyr_messages_heard(const uint8_t *data, uint32_t bytes)
{
	smlm_message_fate_t fate = SMLM_MESSAGE_NONE;

	for (uint32_t i = 0; i < PLACES && fate == SMLM_MESSAGE_NONE; i++) {
		if (held[i] != NULL)
			fate = smlm_messages_hear_for(held[i], data, bytes);
	}
	add_to(&counts.fates[fate], 1);
}

void
smlm_zephyr_messages_heard_older(void)
{
	add_to(&counts.older, 1);
}

void
smlm_zephyr_messages_sent(uint32_t packets)
{
	add_to(&counts.packets, packets);
	atomic_store_explicit(&on_air, false, memory_order_release);
	smlm_bluetooth_wake();
}

/* ---- the driver's thread ---- */

bool
smlm_messages_held(void)
{
	return (held[TEXTS] != NULL || held[VOICES] != NULL);
}

/* The message whose turn it was goes, as one that went out or that was given up. */
static void
end_sending(bool sent)
{
	const uint32_t place = sending.place;

	add_to(sent ? &counts.sent : &counts.given_up, 1);
	__builtin_memset(&sending, 0, sizeof(sending));
	smlm_messages_done(held[place]);
	if (place == TEXTS)
		voice.had_turn = false;
	else
		voice.over = smlm_zephyr_uptime_ms() + SMLM_BLUETOOTH_VOICE_HELD_MS;
}

bool
smlm_messages_begin(void)
{
	if (!smlm_messages_held())
		return (true);
	if (sending.deadline != 0)
		end_sending(false);
	/* The rest of a voice has to have an address drawn in the radio as it is now. */
	__builtin_memset(&voice, 0, sizeof(voice));
	atomic_store_explicit(&on_air, false, memory_order_relaxed);
	__builtin_memset(&listening, 0, sizeof(listening));
	return (smlm_zephyr_messages_begin());
}

void
smlm_messages_forget(void)
{
	if (smlm_messages_held())
		smlm_zephyr_messages_end_counting();
	held[TEXTS] = held[VOICES] = NULL;
	smlm_messages_ready = smlm_voice_messages_ready = (smlm_ready_t){ 0 };
	__builtin_memset(&sending, 0, sizeof(sending));
	__builtin_memset(&voice, 0, sizeof(voice));
	__builtin_memset(&listening, 0, sizeof(listening));
}

/*
 * The data lies on the thread's stack for the length of the call, in which Zephyr
 * copies it.
 */
[[gnu::noinline]] static bool
hand_over(smlm_message_going_t *next)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	if (sending.place == TEXTS)
		next->message.header.number = smlm_zephyr_messages_chance();
	return (smlm_zephyr_messages_lay(data, smlm_message_lay(&next->message, data)));
}

/* A block's part of the time begins behind the last one's, or now where it is late. */
static uint64_t
next_of_voice(uint64_t now)
{
	const uint64_t next = voice.pace + SMLM_BLUETOOTH_VOICE_PACE_MS;

	voice.pace = next > now ? next : now;
	return (voice.pace + smlm_zephyr_messages_chance() % SMLM_BLUETOOTH_VOICE_DRAWN_MS);
}

/* What is sent once has no time to keep orders apart. */
static uint64_t
next_start(bool once, uint64_t now)
{
	const uint64_t drawn = sending.began +
	    smlm_message_moment(sending.starts, smlm_zephyr_messages_chance());

	if (once)
		return (now);
	return (drawn > now + APART_MS ? drawn : now + APART_MS);
}

/* The radio has taken a step of the message, and has as long again for the next. */
static void
note_step(uint64_t now)
{
	sending.deadline = now + SMLM_BLUETOOTH_MESSAGE_REFUSED_MS;
}

/* Starts the longer packet once, whose end can be told before Zephyr's call returns. */
static bool
start(void)
{
	atomic_store_explicit(&on_air, true, memory_order_relaxed);
	if (smlm_zephyr_messages_start())
		return (true);
	atomic_store_explicit(&on_air, false, memory_order_relaxed);
	add_to(&counts.refused, 1);
	return (false);
}

/*
 * Zephyr tells no end of a start whose longer packet had to give way to other work of the
 * radio, and would try it for ever.  It counts as spent: the others are the remedy.
 */
static void
give_up_start(void)
{
	smlm_zephyr_messages_stop();
	atomic_store_explicit(&on_air, false, memory_order_relaxed);
	sending.untold++;
	add_to(&counts.untold, 1);
}

static smlm_message_going_t *
next_of(uint32_t place)
{
	return (held[place] == NULL ? NULL : smlm_messages_next(held[place]));
}

/*
 * The message whose turn it is, or null.  A voice that was begun has every turn until it is
 * over, and where a text and a voice both wait they take turns.
 */
static smlm_message_going_t *
whose_turn(uint64_t now)
{
	smlm_message_going_t *const text = next_of(TEXTS);
	smlm_message_going_t *const block = next_of(VOICES);

	if (sending.deadline != 0)
		return (sending.place == TEXTS ? text : block);
	if (voice.has_turn && (voice.blocks == TURN_BLOCKS || (block == NULL ?
	    now >= voice.over : block->message.header.number != voice.number)))
		voice.has_turn = false;
	if (voice.has_turn)
		return (block);
	return (block == NULL || (text != NULL && voice.had_turn) ? text : block);
}

/* A voice has one address for all its blocks, which is drawn with the first of its turn. */
static void
take_up(const smlm_message_going_t *next, uint64_t now)
{
	sending.place = smlm_message_form_is_voice(next->message.header.form) ? VOICES : TEXTS;
	note_step(now);
	if (sending.place == TEXTS)
		return;
	sending.hidden = voice.has_turn;
	if (!voice.has_turn) {
		voice.has_turn = voice.had_turn = true;
		voice.refused = false;
		voice.number = next->message.header.number;
		voice.blocks = 0;
	}
	voice.blocks++;
}

/*
 * Goes on with the message whose turn it is as far as it can, and answers when to look
 * again.  It ends with its last start or, where the radio takes no step of it in time,
 * without, and is given up where no start of it is known to have ended.  With a block that
 * the radio refused for so long the rest of its voice is given up, which nobody would
 * understand.
 */
static uint64_t
go_on(smlm_message_going_t *next)
{
	const uint64_t now = smlm_zephyr_uptime_ms();

	if (sending.deadline == 0)
		take_up(next, now);
	if (sending.place == VOICES && voice.refused) {
		end_sending(false);
		return (now);
	}
	if (atomic_load_explicit(&on_air, memory_order_acquire)) {
		if (now < sending.told_by)
			return (sending.told_by);
		give_up_start();
	}
	if (sending.laid && sending.starts == (next->once ? 1 :
	    SMLM_BLUETOOTH_MESSAGE_TIMES)) {
		end_sending(sending.untold < sending.starts);
		return (now);
	}
	if (now < sending.next)
		return (sending.next);
	if (!sending.hidden && smlm_zephyr_messages_hide()) {
		sending.hidden = true;
		sending.next = next->once ? now : now + APART_MS;
		note_step(now);
		return (now);
	}
	if (sending.hidden && !sending.laid && hand_over(next)) {
		sending.laid = true;
		sending.began = now;
		sending.next = sending.place == VOICES ? next_of_voice(now) :
		    next_start(next->once, now);
		note_step(now);
		return (now);
	}
	if (sending.laid && start()) {
		sending.starts++;
		sending.told_by = now + TOLD_WITHIN_MS;
		sending.next = next_start(next->once, now);
		note_step(now);
		return (now);
	}
	if (now >= sending.deadline) {
		voice.refused = sending.place == VOICES;
		end_sending(false);
		return (now);
	}
	return (now + SMLM_BLUETOOTH_MESSAGE_PAUSE_MS);
}

/* The one sender, which takes a message whole before the next one. */
static uint64_t
send_messages(void)
{
	smlm_message_going_t *next;

	while ((next = whose_turn(smlm_zephyr_uptime_ms())) != NULL) {
		const uint64_t again = go_on(next);

		if (again > smlm_zephyr_uptime_ms())
			return (again);
	}
	return (voice.has_turn ? voice.over : UINT64_MAX);
}

/* The message on its way waits behind what was just ordered as behind an order of its own. */
static void
put_off_order(void)
{
	const uint64_t next = smlm_zephyr_uptime_ms() + APART_MS;

	if (sending.next < next)
		sending.next = next;
}

/*
 * Has the receiver be on as it is wanted, and off while too much is kept from the engine's
 * thread, and answers when to look again.
 */
static uint64_t
see_to_listening(void)
{
	const uint64_t now = smlm_zephyr_uptime_ms();
	uint32_t owes_ms = smlm_zephyr_messages_owes_ms();
	uint16_t interval, window;
	uint64_t paid;
	bool is_deaf, done;

	smlm_bluetooth_lock();
	if (!wanted.is_bounded)
		owes_ms = 0;
	interval = wanted.interval;
	window = owes_ms > 0 ? 0 : wanted.window;
	smlm_bluetooth_unlock();
	paid = owes_ms > 0 ? now + owes_ms : UINT64_MAX;
	if (interval == listening.interval && window == listening.window)
		return (paid);
	if (now < listening.again)
		return (listening.again);
	is_deaf = listening.window == 0 || smlm_zephyr_messages_deaf();
	if (is_deaf)
		listening.window = 0;
	done = is_deaf && (window == 0 || smlm_zephyr_messages_listen(interval, window));
	put_off_order();
	if (!done) {
		/* A receiver that is to be off and is not costs more with each packet. */
		listening.again = now + (is_deaf ? SMLM_BLUETOOTH_UPDATE_PAUSE_MS :
		    SMLM_BLUETOOTH_MESSAGE_PAUSE_MS);
		return (listening.again);
	}
	if (window == 0 && owes_ms > 0)
		add_to(&counts.stops, 1);
	listening.interval = interval;
	listening.window = window;
	return (paid);
}

void
smlm_messages_give_up(void)
{
	for (uint32_t i = 0; i < PLACES; i++) {
		while (next_of(i) != NULL) {
			sending.place = i;
			end_sending(false);
		}
	}
	__builtin_memset(&voice, 0, sizeof(voice));
}

uint64_t
smlm_messages_work(void)
{
	uint64_t listen, send;

	if (!smlm_messages_held())
		return (UINT64_MAX);
	listen = see_to_listening();
	send = send_messages();
	return (listen < send ? listen : send);
}
