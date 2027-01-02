/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Messages between boards in the radio driver: board_messages.h. */

#include <stdatomic.h>

#include "bluetooth_port.h"
#include "board_messages.h"

typedef struct outgoing {
	smlm_message_t	message;
	bool		once;
} outgoing_t;

/* Under the lock, but that the driver's thread alone reads the oldest to be sent. */
static struct {
	bool			held;
	uint8_t			group;
	smlm_messages_heard_t	heard;
	outgoing_t		going[SMLM_BLUETOOTH_MESSAGES_OUT];
	uint32_t		first, count;
	smlm_messages_counts_t	counts;
	uint16_t		interval, window;	/* as the listening is wanted */
} box;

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

void
smlm_messages_hold(uint8_t group)
{
	smlm_bluetooth_lock();
	box.held = true;
	box.group = group;
	box.interval = box.window = SMLM_BLUETOOTH_LISTEN_INTERVAL;
	smlm_bluetooth_unlock();
}

bool
smlm_messages_send(const smlm_message_t *message, bool once)
{
	bool taken;

	if (message->header.content_bytes > sizeof(message->content))
		return (false);
	smlm_bluetooth_lock();
	taken = box.count < SMLM_BLUETOOTH_MESSAGES_OUT;
	if (taken)
		box.going[(box.first + box.count++) % SMLM_BLUETOOTH_MESSAGES_OUT] =
		    (outgoing_t){ .message = *message, .once = once };
	smlm_bluetooth_unlock();
	if (taken)
		smlm_bluetooth_wake();
	return (taken);
}

bool
smlm_messages_take(smlm_message_t *message)
{
	bool taken;

	smlm_bluetooth_lock();
	taken = smlm_messages_take_heard(&box.heard, message);
	smlm_bluetooth_unlock();
	return (taken);
}

void
smlm_messages_listen(uint16_t interval, uint16_t window)
{
	smlm_bluetooth_lock();
	box.interval = interval;
	box.window = window;
	smlm_bluetooth_unlock();
	smlm_bluetooth_wake();
}

smlm_messages_counts_t
smlm_messages_count(void)
{
	smlm_messages_counts_t counts;

	smlm_bluetooth_lock();
	counts = box.counts;
	smlm_bluetooth_unlock();
	return (counts);
}

/* ---- Zephyr's thread ---- */

void
smlm_zephyr_messages_heard(const uint8_t *data, uint32_t bytes)
{
	smlm_bluetooth_lock();
	box.counts.fates[smlm_messages_hear(&box.heard, box.group, data, bytes)]++;
	smlm_bluetooth_unlock();
}

void
smlm_zephyr_messages_heard_older(void)
{
	smlm_bluetooth_lock();
	box.counts.older++;
	smlm_bluetooth_unlock();
}

void
smlm_zephyr_messages_sent(uint32_t packets)
{
	smlm_bluetooth_lock();
	box.counts.packets += packets;
	smlm_bluetooth_unlock();
	atomic_store_explicit(&on_air, false, memory_order_release);
	smlm_bluetooth_wake();
}

/* ---- the driver's thread ---- */

bool
smlm_messages_held(void)
{
	return (box.held);
}

/* The oldest message goes, as one that went out or that was given up. */
static void
end_sending(bool sent)
{
	smlm_bluetooth_lock();
	box.first = (box.first + 1) % SMLM_BLUETOOTH_MESSAGES_OUT;
	box.count--;
	if (sent)
		box.counts.sent++;
	else
		box.counts.given_up++;
	smlm_bluetooth_unlock();
	__builtin_memset(&sending, 0, sizeof(sending));
}

bool
smlm_messages_begin(void)
{
	if (!box.held)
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
	__builtin_memset(&box, 0, sizeof(box));
	__builtin_memset(&sending, 0, sizeof(sending));
	__builtin_memset(&listening, 0, sizeof(listening));
}

/*
 * The data lies on the thread's stack for the length of the call, in which Zephyr
 * copies it.
 */
[[gnu::noinline]] static bool
hand_over(outgoing_t *oldest)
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
	smlm_bluetooth_lock();
	box.counts.refused++;
	smlm_bluetooth_unlock();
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
	smlm_bluetooth_lock();
	box.counts.untold++;
	smlm_bluetooth_unlock();
}

/*
 * Goes on with the oldest message as far as it can, and answers when to look again.  It
 * ends with its last start or, where the radio takes no step of it in time, without, and
 * is given up where no start of it is known to have ended.
 */
static uint64_t
send_oldest(void)
{
	outgoing_t *oldest = &box.going[box.first];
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

static uint32_t
count_to_send(void)
{
	uint32_t count;

	smlm_bluetooth_lock();
	count = box.count;
	smlm_bluetooth_unlock();
	return (count);
}

static uint64_t
send_messages(void)
{
	while (count_to_send() > 0) {
		const uint64_t again = send_oldest();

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
	interval = box.interval;
	window = box.window;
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

uint64_t
smlm_messages_work(void)
{
	uint64_t listen, send;

	if (!box.held)
		return (UINT64_MAX);
	listen = see_to_listening();
	send = send_messages();
	return (listen < send ? listen : send);
}
