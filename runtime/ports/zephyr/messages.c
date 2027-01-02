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
 * Whose place has the messages, or null, and how the radio is to listen: the engine's
 * thread writes both before the driver's thread starts, and that one forgets the place at
 * its end.  A second kind of what boards say, as a voice is, is to be one more place here.
 */
static smlm_board_messages_t *held;
static struct {
	uint16_t	interval, window;	/* under the lock */
} wanted;

smlm_ready_t smlm_messages_ready;

/* A start takes some 15 ms, and a phone's or a stranger's packet holds it up for a few. */
enum { TOLD_WITHIN_MS = 100 };

/*
 * How far the driver's thread is with the oldest message: none was begun while it has
 * no deadline, by which the radio has to take the next step of it.
 */
static struct {
	uint64_t	deadline;
	uint64_t	began;		/* when Zephyr took its data, */
	bool		laid;		/* which it has */
	uint32_t	starts, untold;	/* and those whose end was not told */
	uint64_t	told_by;	/* the latest moment for that of the last one */
	uint64_t	next;		/* the moment of the next start */
} sending;

/* A start that Zephyr has not told the end of.  Its thread clears it. */
static atomic_bool on_air;

/* How the receiver is on, and when to try again what Zephyr refused of it. */
static struct {
	uint16_t	interval, window;
	uint64_t	again;
} listening;

/* ---- the engine's thread ---- */

/* Every function of the device is handed its place for its state. */
static_assert(offsetof(smlm_board_messages_t, messages) == 0);

void
smlm_messages_hold(smlm_board_messages_t *place, smlm_ready_t *ready, uint8_t group)
{
	__builtin_memset(place, 0, sizeof(*place));
	smlm_messages_configure(&place->messages, ready, group);
	wanted.interval = wanted.window = SMLM_BLUETOOTH_LISTEN_INTERVAL;
	held = place;
}

void
smlm_board_messages_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	(void)state;
	(void)strings;
	(void)end;
	smlm_messages_hold(storage, ready,
	    (uint8_t)parameters[SMLM_KINDS_PARAMETER_Packet_messages_group]);
}

void
smlm_messages_listen(uint16_t interval, uint16_t window)
{
	smlm_bluetooth_lock();
	wanted.interval = interval;
	wanted.window = window;
	smlm_bluetooth_unlock();
	smlm_bluetooth_wake();
}

smlm_messages_counts_t
smlm_messages_count(void)
{
	smlm_messages_counts_t counts = { 0 };

	smlm_bluetooth_lock();
	if (held != NULL)
		counts = held->counts;
	smlm_bluetooth_unlock();
	return (counts);
}

static void
add_to(uint32_t *count, uint32_t more)
{
	smlm_bluetooth_lock();
	*count += more;
	smlm_bluetooth_unlock();
}

/* ---- Zephyr's thread ---- */

void
smlm_zephyr_messages_heard(const uint8_t *data, uint32_t bytes)
{
	add_to(&held->counts.fates[smlm_messages_hear_for(&held->messages, data, bytes)], 1);
}

void
smlm_zephyr_messages_heard_older(void)
{
	add_to(&held->counts.older, 1);
}

void
smlm_zephyr_messages_sent(uint32_t packets)
{
	add_to(&held->counts.packets, packets);
	atomic_store_explicit(&on_air, false, memory_order_release);
	smlm_bluetooth_wake();
}

/* ---- the driver's thread ---- */

bool
smlm_messages_held(void)
{
	return (held != NULL);
}

/* The oldest message goes, as one that went out or that was given up. */
static void
end_sending(bool sent)
{
	add_to(sent ? &held->counts.sent : &held->counts.given_up, 1);
	__builtin_memset(&sending, 0, sizeof(sending));
	smlm_messages_done(&held->messages);
}

bool
smlm_messages_begin(void)
{
	if (held == NULL)
		return (true);
	if (sending.deadline != 0)
		end_sending(false);
	atomic_store_explicit(&on_air, false, memory_order_relaxed);
	__builtin_memset(&listening, 0, sizeof(listening));
	return (smlm_zephyr_messages_begin());
}

void
smlm_messages_forget(void)
{
	held = NULL;
	smlm_messages_ready = (smlm_ready_t){ 0 };
	__builtin_memset(&sending, 0, sizeof(sending));
	__builtin_memset(&listening, 0, sizeof(listening));
}

/*
 * The data lies on the thread's stack for the length of the call, in which Zephyr
 * copies it.
 */
[[gnu::noinline]] static bool
hand_over(smlm_message_going_t *oldest)
{
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	oldest->message.header.number = smlm_zephyr_messages_chance();
	return (smlm_zephyr_messages_lay(data, smlm_message_lay(&oldest->message, data)));
}

static uint64_t
next_moment(bool once)
{
	return (once ? sending.began : sending.began +
	    smlm_message_moment(sending.starts, smlm_zephyr_messages_chance()));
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
	add_to(&held->counts.refused, 1);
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
	add_to(&held->counts.untold, 1);
}

/*
 * Goes on with the oldest message as far as it can, and answers when to look again.  It
 * ends with its last start or, where the radio takes no step of it in time, without, and
 * is given up where no start of it is known to have ended.
 */
static uint64_t
go_on(smlm_message_going_t *oldest)
{
	const uint64_t now = smlm_zephyr_uptime_ms();

	if (sending.deadline == 0)
		note_step(now);
	if (atomic_load_explicit(&on_air, memory_order_acquire)) {
		if (now < sending.told_by)
			return (sending.told_by);
		give_up_start();
	}
	if (sending.laid && sending.starts == (oldest->once ? 1 :
	    SMLM_BLUETOOTH_MESSAGE_TIMES)) {
		end_sending(sending.untold < sending.starts);
		return (now);
	}
	if (sending.laid && now < sending.next)
		return (sending.next);
	if (!sending.laid && hand_over(oldest)) {
		sending.laid = true;
		sending.began = now;
		sending.next = next_moment(oldest->once);
		note_step(now);
		return (now);
	}
	if (sending.laid && start()) {
		sending.starts++;
		sending.told_by = now + TOLD_WITHIN_MS;
		sending.next = next_moment(oldest->once);
		note_step(now);
		return (now);
	}
	if (now >= sending.deadline) {
		end_sending(false);
		return (now);
	}
	return (now + SMLM_BLUETOOTH_MESSAGE_PAUSE_MS);
}

/* The one sender, which takes a message whole before the next one. */
static uint64_t
send_messages(void)
{
	smlm_message_going_t *oldest;

	while ((oldest = smlm_messages_next(&held->messages)) != NULL) {
		const uint64_t again = go_on(oldest);

		if (again > smlm_zephyr_uptime_ms())
			return (again);
	}
	return (UINT64_MAX);
}

/* Has the receiver be on as it is wanted, and answers when to try again. */
static uint64_t
see_to_listening(void)
{
	uint16_t interval, window;
	bool done;

	smlm_bluetooth_lock();
	interval = wanted.interval;
	window = wanted.window;
	smlm_bluetooth_unlock();
	if (interval == listening.interval && window == listening.window)
		return (UINT64_MAX);
	if (smlm_zephyr_uptime_ms() < listening.again)
		return (listening.again);
	done = listening.window == 0 || smlm_zephyr_messages_deaf();
	if (done) {
		listening.window = 0;
		done = window == 0 || smlm_zephyr_messages_listen(interval, window);
	}
	if (!done) {
		listening.again = smlm_zephyr_uptime_ms() + SMLM_BLUETOOTH_UPDATE_PAUSE_MS;
		return (listening.again);
	}
	listening.interval = interval;
	listening.window = window;
	return (UINT64_MAX);
}

void
smlm_messages_give_up(void)
{
	while (held != NULL && smlm_messages_next(&held->messages) != NULL)
		end_sending(false);
}

uint64_t
smlm_messages_work(void)
{
	uint64_t listen, send;

	if (held == NULL)
		return (UINT64_MAX);
	listen = see_to_listening();
	send = send_messages();
	return (listen < send ? listen : send);
}
