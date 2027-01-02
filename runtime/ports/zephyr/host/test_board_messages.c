/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver's part of messages between boards (board_messages.h) over a radio that the
 * test scripts: a start ends after a few milliseconds of the test's clock, or is
 * refused, or is never told to have ended.
 */

#include <string.h>

#include "bluetooth_port.h"
#include "board_messages.h"
#include "unit.h"

#define	COUNT_OF(a)	(sizeof(a) / sizeof((a)[0]))

enum {
	GROUP = 7,
	AIR_MS = 4,
	PART_MS = SMLM_BLUETOOTH_MESSAGE_SPREAD_MS / SMLM_BLUETOOTH_MESSAGE_TIMES,
	STARTS_MOST = 2 * UINT8_MAX + 50,
};

static struct {
	uint64_t	now;
	uint64_t	ends;		/* of the start that is on the air, or 0 */
	bool		refuses_starts, refuses_listening, refuses_hiding, tells_nothing;
	bool		refuses_deafness;
	uint32_t	begins, hides, lays, stops, deafs;
	uint64_t	ordered;	/* when the last order came, */
	uint64_t	nearest;	/* and the least time between two of a message */
	uint32_t	owes_ms;
	uint32_t	turn_ms;	/* that an order for listening takes */
	uint64_t	starts[STARTS_MOST];
	uint32_t	numbers[STARTS_MOST];	/* the message of each start */
	uint8_t		parts[STARTS_MOST];	/* and which part of it */
	uint32_t	start_count;
	uint32_t	number;			/* of the data that was laid */
	uint8_t		part;
	uint16_t	interval, window;
	uint32_t	chance;
	int32_t		locks;
} radio;

static smlm_messages_device_t	place;
static smlm_ready_t		ready;
static const smlm_device_t	entry = SMLM_MESSAGES_ENTRY(0);
static const int64_t		parameters[] = {
	[SMLM_KINDS_PARAMETER_Packet_messages_group] = GROUP
};

static smlm_messages_device_t	voice_place;
static smlm_ready_t		voice_ready;
static const smlm_device_t	voice_entry = SMLM_VOICE_MESSAGES_ENTRY(0);
static const int64_t		voice_parameters[] = {
	[SMLM_KINDS_PARAMETER_Packet_voice_group] = GROUP
};

/* ---- the port ---- */

void
smlm_bluetooth_lock(void)
{
	radio.locks++;
}

void
smlm_bluetooth_unlock(void)
{
	radio.locks--;
}

void
smlm_bluetooth_wake(void)
{
}

void
smlm_bluetooth_ring(void)
{
}

uint64_t
smlm_zephyr_uptime_ms(void)
{
	return (radio.now);
}

bool
smlm_zephyr_messages_begin(void)
{
	radio.begins++;
	return (true);
}

static void
note_order(void)
{
	if (radio.now - radio.ordered < radio.nearest)
		radio.nearest = radio.now - radio.ordered;
	radio.ordered = radio.now;
}

bool
smlm_zephyr_messages_hide(void)
{
	if (radio.refuses_hiding)
		return (false);
	note_order();
	radio.hides++;
	return (true);
}

void
smlm_zephyr_messages_end_counting(void)
{
}

uint32_t
smlm_zephyr_messages_owes_ms(void)
{
	return (radio.owes_ms);
}

bool
smlm_zephyr_messages_lay(const uint8_t *data, uint32_t bytes)
{
	smlm_message_header_t header = { 0 };

	note_order();
	radio.lays++;
	(void)smlm_message_read(data, bytes, &header);
	radio.number = header.number;
	radio.part = header.part;
	return (true);
}

bool
smlm_zephyr_messages_start(void)
{
	if (radio.refuses_starts || radio.start_count == STARTS_MOST)
		return (false);
	note_order();
	radio.numbers[radio.start_count] = radio.number;
	radio.parts[radio.start_count] = radio.part;
	radio.starts[radio.start_count++] = radio.now;
	radio.ends = radio.now + AIR_MS;
	return (true);
}

void
smlm_zephyr_messages_stop(void)
{
	radio.stops++;
	radio.ends = 0;
}

bool
smlm_zephyr_messages_listen(uint16_t interval, uint16_t window)
{
	if (radio.refuses_listening)
		return (false);
	radio.now += radio.turn_ms;
	note_order();
	radio.interval = interval;
	radio.window = window;
	return (true);
}

bool
smlm_zephyr_messages_deaf(void)
{
	radio.deafs++;
	if (radio.refuses_deafness)
		return (false);
	radio.now += radio.turn_ms;
	note_order();
	radio.window = 0;
	return (true);
}

/* Another number at each call, all over its range. */
uint32_t
smlm_zephyr_messages_chance(void)
{
	radio.chance = radio.chance * 1103515245u + 12345u;
	return (radio.chance);
}

/* ---- the script ---- */

static void
begin(void)
{
	smlm_messages_forget();
	memset(&radio, 0, sizeof(radio));
	ready.signaled = 0;
	radio.now = 1000;
	radio.nearest = UINT64_MAX;
	entry.configure(entry.state, &ready, &place, parameters, NULL, 0);
	(void)smlm_messages_begin();
}

/* Lets the driver's thread have its way for so long. */
static void
pass(uint64_t ms)
{
	const uint64_t until = radio.now + ms;

	while (radio.now <= until) {
		if (radio.ends != 0 && radio.now >= radio.ends && !radio.tells_nothing) {
			radio.ends = 0;
			smlm_zephyr_messages_sent(1);
		}
		(void)smlm_messages_work();
		radio.now++;
	}
}

static bool
send(bool once)
{
	static const char said[] = "\1heart";
	smlm_lent_t lent;

	if (!smlm_messages_lend_room(&place, &lent))
		return (false);
	memcpy(lent.room, said, sizeof(said) - 1);
	(once ? smlm_messages_accept_once : smlm_messages_accept)(&place,
	    sizeof(said) - 1);
	return (true);
}

static void
hear(uint32_t number)
{
	const smlm_message_t message = {
		.header = { .number = number, .form = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT,
		    .group = GROUP, .parts = 1 },
	};
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	smlm_zephyr_messages_heard(data, smlm_message_lay(&message, data));
}

/* ---- the cases ---- */

static void
test_six_starts(smlm_unit_t *unit)
{
	uint64_t from;

	begin();
	from = radio.now;
	SMLM_CHECK(unit, send(false));
	pass(300);
	SMLM_CHECK_EQ(unit, radio.start_count, SMLM_BLUETOOTH_MESSAGE_TIMES);
	SMLM_CHECK_EQ(unit, radio.lays, 1);
	for (uint32_t i = 0; i < radio.start_count; i++) {
		SMLM_CHECK_EQ(unit, radio.numbers[i], radio.numbers[0]);
		/* Behind the last one's end, where the two moments nearly meet. */
		SMLM_CHECK(unit, radio.starts[i] >= from + i * PART_MS);
		SMLM_CHECK(unit, radio.starts[i] < from + (i + 1) * PART_MS + AIR_MS + 1);
	}
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().packets, SMLM_BLUETOOTH_MESSAGE_TIMES);
	SMLM_CHECK_EQ(unit, radio.locks, 0);
}

static void
test_one_behind_the_other(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(false));
	SMLM_CHECK(unit, send(false));
	SMLM_CHECK(unit, !send(false));
	pass(600);
	SMLM_CHECK_EQ(unit, radio.start_count, 2 * SMLM_BLUETOOTH_MESSAGE_TIMES);
	SMLM_CHECK_EQ(unit, radio.numbers[0], radio.numbers[5]);
	SMLM_CHECK_EQ(unit, radio.numbers[6], radio.numbers[11]);
	SMLM_CHECK(unit, radio.numbers[0] != radio.numbers[6]);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 2);
	SMLM_CHECK(unit, send(false));
}

static void
test_once(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(true));
	SMLM_CHECK(unit, send(true));
	pass(3 * AIR_MS);
	SMLM_CHECK_EQ(unit, radio.start_count, 2);
	SMLM_CHECK(unit, radio.starts[1] - radio.starts[0] <= AIR_MS + 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 2);
}

/* A message that the radio refuses for a second is given up, and the next is tried. */
static void
test_refused(smlm_unit_t *unit)
{
	begin();
	radio.refuses_starts = true;
	SMLM_CHECK(unit, send(false));
	SMLM_CHECK(unit, send(false));
	pass(SMLM_BLUETOOTH_MESSAGE_REFUSED_MS - 10);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 0);
	pass(50);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 1);
	radio.refuses_starts = false;
	pass(300);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
	SMLM_CHECK_EQ(unit, radio.start_count, SMLM_BLUETOOTH_MESSAGE_TIMES);
}

/* A short refusal costs a message none of its starts. */
static void
test_refused_for_a_while(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(false));
	pass(100);
	radio.refuses_starts = true;
	pass(200);
	radio.refuses_starts = false;
	pass(200);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
	SMLM_CHECK_EQ(unit, radio.start_count, SMLM_BLUETOOTH_MESSAGE_TIMES);
}

static void
test_end_untold(smlm_unit_t *unit)
{
	begin();
	radio.tells_nothing = true;
	SMLM_CHECK(unit, send(false));
	pass(SMLM_BLUETOOTH_MESSAGE_REFUSED_MS + 100);
	SMLM_CHECK_EQ(unit, radio.stops, SMLM_BLUETOOTH_MESSAGE_TIMES);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 1);
	radio.tells_nothing = false;
	SMLM_CHECK(unit, send(false));
	pass(300);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
}

/* One start that gives way to other work of the radio costs that one alone. */
static void
test_one_end_untold(smlm_unit_t *unit)
{
	begin();
	radio.tells_nothing = true;
	SMLM_CHECK(unit, send(false));
	pass(24);
	SMLM_CHECK_EQ(unit, radio.start_count, 1);
	radio.ends = 0;
	radio.tells_nothing = false;
	pass(600);
	SMLM_CHECK_EQ(unit, radio.start_count, SMLM_BLUETOOTH_MESSAGE_TIMES);
	SMLM_CHECK_EQ(unit, radio.stops, 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().untold, 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
}

/* What a holder's end finds on its way still goes out, before what the next one sends. */
static void
test_holder_ends(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(false));
	pass(50);
	smlm_messages_reset(&place, smlm_messages_ends[0]);
	SMLM_CHECK(unit, send(false));
	pass(600);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 2);
	SMLM_CHECK_EQ(unit, radio.numbers[0], radio.numbers[5]);
	SMLM_CHECK(unit, radio.numbers[0] != radio.numbers[6]);
}

/* The orders of a message are no two in a row of the LEDs, which takes 3 ms. */
static void
test_orders_apart(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(false));
	pass(300);
	SMLM_CHECK_EQ(unit, radio.start_count, SMLM_BLUETOOTH_MESSAGE_TIMES);
	SMLM_CHECK(unit, radio.hides == 1 && radio.nearest >= 4);
}

/* No message goes out under the board's own address. */
static void
test_not_hidden(smlm_unit_t *unit)
{
	begin();
	radio.refuses_hiding = true;
	SMLM_CHECK(unit, send(false));
	pass(SMLM_BLUETOOTH_MESSAGE_REFUSED_MS + 100);
	SMLM_CHECK(unit, radio.start_count == 0 && radio.lays == 0);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 1);
}

/* The receiver is off while too much was kept from the engine, and on again behind it. */
static void
test_owes(smlm_unit_t *unit)
{
	begin();
	pass(10);
	SMLM_CHECK(unit, radio.window > 0);
	radio.owes_ms = 20;
	pass(10);
	SMLM_CHECK_EQ(unit, radio.window, 0);
	SMLM_CHECK_EQ(unit, smlm_messages_count().stops, 1);
	SMLM_CHECK(unit, smlm_messages_work() == radio.now + 20);
	radio.owes_ms = 0;
	pass(10);
	SMLM_CHECK(unit, radio.window > 0);
	/* For one who measures a flood without the bound. */
	smlm_messages_listen(SMLM_BLUETOOTH_LISTEN_INTERVAL, SMLM_BLUETOOTH_LISTEN_INTERVAL,
	    false);
	radio.owes_ms = 20;
	pass(10);
	SMLM_CHECK(unit, radio.window > 0);
}

/* A board's table is refused whole for an entry without a place or a room for it. */
static void
test_entry(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, entry.places, 1);
	SMLM_CHECK_EQ(unit, entry.storage.fixed, sizeof(place));
}

/* Without Bluetooth what was accepted is given up, and who was refused is told of room. */
static void
test_no_radio(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(false) && send(false) && !send(false));
	smlm_messages_give_up();
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 2);
	SMLM_CHECK(unit, ready.signaled != 0);
	SMLM_CHECK(unit, send(false));
}

/* A send that was refused is told once the radio is done with a message. */
static void
test_told_of_room(smlm_unit_t *unit)
{
	begin();
	SMLM_CHECK(unit, send(false) && send(false) && !send(false));
	pass(100);
	SMLM_CHECK_EQ(unit, ready.signaled, 0);
	pass(200);
	SMLM_CHECK(unit, ready.signaled != 0);
}

/* Zephyr's host starts anew: what was on its way is lost, and nothing else. */
static void
test_host_again(smlm_unit_t *unit)
{
	begin();
	pass(10);
	SMLM_CHECK(unit, send(false));
	SMLM_CHECK(unit, send(false));
	pass(100);
	radio.ends = 0;
	radio.window = 0;
	SMLM_CHECK(unit, smlm_messages_begin());
	SMLM_CHECK_EQ(unit, radio.begins, 2);
	pass(300);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
	SMLM_CHECK_EQ(unit, radio.window, SMLM_BLUETOOTH_LISTEN_INTERVAL);
}

static void
test_listening(smlm_unit_t *unit)
{
	begin();
	radio.refuses_listening = true;
	pass(10);
	SMLM_CHECK_EQ(unit, radio.window, 0);
	radio.refuses_listening = false;
	pass(SMLM_BLUETOOTH_UPDATE_PAUSE_MS);
	SMLM_CHECK_EQ(unit, radio.window, SMLM_BLUETOOTH_LISTEN_INTERVAL);
	SMLM_CHECK_EQ(unit, radio.interval, SMLM_BLUETOOTH_LISTEN_INTERVAL);
	smlm_messages_listen(80, 20, true);
	pass(1);
	SMLM_CHECK_EQ(unit, radio.deafs, 1);
	SMLM_CHECK_EQ(unit, radio.window, 20);
	smlm_messages_listen(80, 0, true);
	pass(1);
	SMLM_CHECK_EQ(unit, radio.deafs, 2);
	SMLM_CHECK_EQ(unit, radio.window, 0);
}

/* A stop that is refused is tried again soon, also one for another way to listen. */
static void
test_stop_refused(smlm_unit_t *unit)
{
	begin();
	pass(10);
	radio.refuses_deafness = true;
	radio.owes_ms = 20;
	pass(5);
	radio.refuses_deafness = false;
	pass(2 * SMLM_BLUETOOTH_MESSAGE_PAUSE_MS);
	SMLM_CHECK_EQ(unit, radio.window, 0);
	radio.owes_ms = 0;
	pass(10);
	radio.refuses_deafness = true;
	smlm_messages_listen(80, 20, true);
	pass(5);
	radio.refuses_deafness = false;
	radio.owes_ms = 20;
	pass(2 * SMLM_BLUETOOTH_MESSAGE_PAUSE_MS);
	SMLM_CHECK_EQ(unit, radio.window, 0);
}

/* No order of a message follows at once on those for listening, which take a while. */
static void
test_orders_behind_listening(smlm_unit_t *unit)
{
	begin();
	pass(10);
	radio.turn_ms = 6;
	radio.nearest = UINT64_MAX;
	SMLM_CHECK(unit, send(false));
	for (uint32_t i = 0; i < 20; i++) {
		radio.owes_ms = i % 2 == 0 ? 5 : 0;
		pass(20);
	}
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, 1);
	SMLM_CHECK(unit, radio.nearest >= 4);
}

static void
test_heard(smlm_unit_t *unit)
{
	smlm_lent_t lent;

	begin();
	hear(1);
	hear(1);
	hear(2);
	smlm_zephyr_messages_heard((const uint8_t[]){ 1, 0xFF }, 2);
	smlm_zephyr_messages_heard_older();
	SMLM_CHECK_EQ(unit, smlm_messages_count().fates[SMLM_MESSAGE_NEW], 2);
	SMLM_CHECK_EQ(unit, smlm_messages_count().fates[SMLM_MESSAGE_REPEAT], 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().fates[SMLM_MESSAGE_NONE], 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().older, 1);
	SMLM_CHECK(unit, ready.signaled != 0);
	for (uint32_t i = 0; i < 2; i++) {
		SMLM_CHECK(unit, smlm_messages_lend_oldest(&place, &lent));
		smlm_messages_taken(&place, 0);
	}
	SMLM_CHECK(unit, !smlm_messages_lend_oldest(&place, &lent));
}

/* ---- voices ---- */

/* Texts and voices, each with a place of its own. */
static void
begin_both(void)
{
	begin();
	voice_ready.signaled = 0;
	voice_entry.configure(voice_entry.state, &voice_ready, &voice_place, voice_parameters,
	    NULL, 0);
}

static bool
send_block(uint32_t number, uint8_t part)
{
	smlm_message_header_t header = { .number = number, .part = part, .parts = 255,
	    .form = SMLM_BLUETOOTH_MESSAGE_FORM_VOICE };
	smlm_lent_t lent;

	if (!smlm_messages_lend_room(&voice_place, &lent))
		return (false);
	memcpy(lent.room, &header.number, sizeof(header) - sizeof(header.content_bytes));
	smlm_messages_accept(&voice_place, lent.length);
	return (true);
}

/* A program that hands over so many blocks, each as soon as there is room. */
static void
speak(smlm_unit_t *unit, uint32_t number, uint8_t count)
{
	for (uint8_t part = 0; part < count; ) {
		if (send_block(number, part))
			part++;
		else
			pass(0);
		SMLM_CHECK(unit, radio.now < 100000);
	}
}

/* A block in each 10 ms, in its first half, all under one address and with one number. */
static void
test_voice_pace(smlm_unit_t *unit)
{
	enum { BLOCKS = 40 };
	uint64_t from;

	begin_both();
	pass(10);		/* in which the receiver is turned on */
	from = radio.now;
	speak(unit, 77, BLOCKS);
	pass(30);
	SMLM_CHECK_EQ(unit, radio.start_count, BLOCKS);
	SMLM_CHECK_EQ(unit, radio.hides, 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().sent, BLOCKS);
	for (uint32_t i = 0; i < BLOCKS; i++) {
		const uint64_t part = from + i * SMLM_BLUETOOTH_VOICE_PACE_MS;

		SMLM_CHECK_EQ(unit, radio.numbers[i], 77);
		SMLM_CHECK_EQ(unit, radio.parts[i], i);
		SMLM_CHECK(unit, radio.starts[i] >= part);
		SMLM_CHECK(unit, radio.starts[i] < part + SMLM_BLUETOOTH_VOICE_DRAWN_MS + 1);
	}
	SMLM_CHECK_EQ(unit, radio.locks, 0);
}

/* No text comes into a voice, also where the program is late with a block, but behind it. */
static void
test_text_behind_voice(smlm_unit_t *unit)
{
	enum { BLOCKS = 10 };

	begin_both();
	speak(unit, 77, BLOCKS / 2);
	SMLM_CHECK(unit, send(false));
	pass(SMLM_BLUETOOTH_VOICE_HELD_MS);
	for (uint8_t part = BLOCKS / 2; part < BLOCKS; part++) {
		SMLM_CHECK(unit, send_block(77, part));
		pass(SMLM_BLUETOOTH_VOICE_HELD_MS - 10);
	}
	SMLM_CHECK_EQ(unit, radio.start_count, BLOCKS);
	pass(300);
	SMLM_CHECK_EQ(unit, radio.start_count, BLOCKS + SMLM_BLUETOOTH_MESSAGE_TIMES);
	for (uint32_t i = 0; i < radio.start_count; i++)
		SMLM_CHECK_EQ(unit, radio.numbers[i] == 77, i < BLOCKS);
	/* The text had an address of its own. */
	SMLM_CHECK_EQ(unit, radio.hides, 2);
}

/* Where both wait they take turns, and a voice behind a voice leaves a text its own. */
static void
test_turns(smlm_unit_t *unit)
{
	enum { TIMES = SMLM_BLUETOOTH_MESSAGE_TIMES };
	static const uint32_t voices[] = { 1, 1, 0, 2, 2, 0 };
	uint32_t at = 0;

	begin_both();
	SMLM_CHECK(unit, send_block(1, 0) && send_block(1, 1));
	SMLM_CHECK(unit, send(false) && send(false));
	while (!send_block(2, 0))
		pass(0);
	while (!send_block(2, 1))
		pass(0);
	pass(800);
	SMLM_CHECK_EQ(unit, radio.start_count, 4 + 2 * TIMES);
	for (size_t i = 0; i < COUNT_OF(voices); i++) {
		if (voices[i] != 0) {
			SMLM_CHECK_EQ(unit, radio.numbers[at], voices[i]);
			at++;
			continue;
		}
		SMLM_CHECK(unit, radio.numbers[at] > 2);
		SMLM_CHECK_EQ(unit, radio.numbers[at], radio.numbers[at + TIMES - 1]);
		at += TIMES;
	}
	/* One address for each of the four, none of which goes out under another's. */
	SMLM_CHECK_EQ(unit, radio.hides, 4);
}

/* A voice that the radio refuses for a second is given up whole, and the next one is not. */
static void
test_voice_refused(smlm_unit_t *unit)
{
	begin_both();
	radio.refuses_starts = true;
	speak(unit, 1, 3);
	SMLM_CHECK(unit, radio.now >= 1000 + SMLM_BLUETOOTH_MESSAGE_REFUSED_MS);
	SMLM_CHECK(unit, radio.now < 1000 + SMLM_BLUETOOTH_MESSAGE_REFUSED_MS + 20);
	speak(unit, 1, 200);
	SMLM_CHECK(unit, radio.now < 1000 + SMLM_BLUETOOTH_MESSAGE_REFUSED_MS + 250);
	radio.refuses_starts = false;
	speak(unit, 1, 20);
	pass(0);
	SMLM_CHECK_EQ(unit, radio.start_count, 0);
	speak(unit, 2, 3);
	pass(50);
	SMLM_CHECK_EQ(unit, radio.start_count, 3);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 223);
}

/*
 * A voice whose number never changes has as many blocks in a turn as a message has in its
 * two rounds.  Then a text that waits goes out.
 */
static void
test_voice_without_end(smlm_unit_t *unit)
{
	enum { TURN = 2 * UINT8_MAX };

	begin_both();
	speak(unit, 77, 1);
	SMLM_CHECK(unit, send(false));
	for (uint32_t i = 1; i < TURN + 10; i++) {
		while (!send_block(77, 0))
			pass(0);
	}
	pass(400);
	SMLM_CHECK_EQ(unit, radio.start_count, TURN + 10 + SMLM_BLUETOOTH_MESSAGE_TIMES);
	for (uint32_t i = 0; i < radio.start_count; i++) {
		SMLM_CHECK_EQ(unit, radio.numbers[i] != 77,
		    i >= TURN && i < TURN + SMLM_BLUETOOTH_MESSAGE_TIMES);
	}
	SMLM_CHECK_EQ(unit, radio.hides, 3);
}

/* Zephyr's host starts anew within a voice: the rest of it has an address drawn there. */
static void
test_host_again_in_voice(smlm_unit_t *unit)
{
	begin_both();
	pass(10);
	speak(unit, 77, 6);
	SMLM_CHECK_EQ(unit, radio.hides, 1);
	radio.ends = 0;
	radio.start_count = 0;
	SMLM_CHECK(unit, smlm_messages_begin());
	speak(unit, 77, 3);
	pass(50);
	SMLM_CHECK(unit, radio.start_count >= 3);
	SMLM_CHECK_EQ(unit, radio.hides, 2);
}

/* The process with the texts ends while another one hears a voice and says one. */
static void
test_holder_of_texts_ends(smlm_unit_t *unit)
{
	smlm_message_t block = {
		.header = { .number = 5, .form = SMLM_BLUETOOTH_MESSAGE_FORM_VOICE,
		    .group = GROUP, .parts = 9 },
	};
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	begin_both();
	speak(unit, 77, 3);
	smlm_zephyr_messages_heard(data, smlm_message_lay(&block, data));
	smlm_messages_reset(&place, smlm_messages_ends[0]);
	block.header.part = 1;
	smlm_zephyr_messages_heard(data, smlm_message_lay(&block, data));
	speak(unit, 77, 3);
	pass(50);
	SMLM_CHECK_EQ(unit, voice_place.heard.count, 2);
	SMLM_CHECK_EQ(unit, radio.start_count, 6);
	SMLM_CHECK_EQ(unit, radio.window, SMLM_BLUETOOTH_LISTEN_INTERVAL);
}

/* Without Bluetooth nothing stays that waits, whichever kind it is of. */
static void
test_no_radio_for_both(smlm_unit_t *unit)
{
	begin_both();
	SMLM_CHECK(unit, send_block(77, 0) && send_block(77, 1) && send(false));
	smlm_messages_give_up();
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 3);
	SMLM_CHECK(unit, send(false) && send(false));
	smlm_messages_give_up();
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 5);
}

/* What is heard goes to the place that is for it, and to none where nobody has that. */
static void
test_voice_heard(smlm_unit_t *unit)
{
	smlm_message_t block = {
		.header = { .number = 5, .form = SMLM_BLUETOOTH_MESSAGE_FORM_VOICE,
		    .group = GROUP, .parts = 9 },
	};
	uint8_t data[SMLM_BLUETOOTH_MESSAGE_BYTES];

	begin();
	smlm_zephyr_messages_heard(data, smlm_message_lay(&block, data));
	SMLM_CHECK_EQ(unit, smlm_messages_count().fates[SMLM_MESSAGE_NONE], 1);
	begin_both();
	smlm_zephyr_messages_heard(data, smlm_message_lay(&block, data));
	SMLM_CHECK_EQ(unit, voice_place.heard.count, 1);
	SMLM_CHECK_EQ(unit, place.heard.count, 0);
	SMLM_CHECK(unit, voice_ready.signaled != 0 && ready.signaled == 0);
	hear(6);
	SMLM_CHECK_EQ(unit, voice_place.heard.count, 1);
	SMLM_CHECK_EQ(unit, place.heard.count, 1);
	SMLM_CHECK_EQ(unit, smlm_messages_count().fates[SMLM_MESSAGE_NEW], 2);
	/* The end of the one holder takes nothing from the other, and listening goes on. */
	entry.reset(&place, smlm_messages_ends[0]);
	pass(1);
	SMLM_CHECK_EQ(unit, voice_place.heard.count, 1);
	SMLM_CHECK_EQ(unit, radio.window, SMLM_BLUETOOTH_LISTEN_INTERVAL);
}

/* Voices alone have the radio listen and send, and without Bluetooth they are given up. */
static void
test_voice_alone(smlm_unit_t *unit)
{
	smlm_messages_forget();
	memset(&radio, 0, sizeof(radio));
	voice_entry.configure(voice_entry.state, &voice_ready, &voice_place, voice_parameters,
	    NULL, 0);
	SMLM_CHECK(unit, smlm_messages_held());
	(void)smlm_messages_begin();
	SMLM_CHECK(unit, send_block(1, 0));
	pass(20);
	SMLM_CHECK_EQ(unit, radio.window, SMLM_BLUETOOTH_LISTEN_INTERVAL);
	SMLM_CHECK_EQ(unit, radio.start_count, 1);
	SMLM_CHECK(unit, send_block(1, 1) && send_block(1, 2) && !send_block(1, 3));
	voice_ready.signaled = 0;
	smlm_messages_give_up();
	SMLM_CHECK(unit, voice_ready.signaled != 0);
	SMLM_CHECK_EQ(unit, smlm_messages_count().given_up, 2);
	SMLM_CHECK(unit, send_block(1, 3) && send_block(1, 4));
}

/* Nobody holds messages: the radio is asked for nothing. */
static void
test_nobody(smlm_unit_t *unit)
{
	begin();
	smlm_messages_forget();
	memset(&radio, 0, sizeof(radio));
	SMLM_CHECK(unit, !smlm_messages_held());
	SMLM_CHECK(unit, smlm_messages_begin());
	SMLM_CHECK(unit, smlm_messages_work() == UINT64_MAX);
	SMLM_CHECK_EQ(unit, radio.begins, 0);
	SMLM_CHECK_EQ(unit, radio.window, 0);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_six_starts),
	SMLM_UNIT_CASE(test_one_behind_the_other),
	SMLM_UNIT_CASE(test_once),
	SMLM_UNIT_CASE(test_refused),
	SMLM_UNIT_CASE(test_refused_for_a_while),
	SMLM_UNIT_CASE(test_end_untold),
	SMLM_UNIT_CASE(test_one_end_untold),
	SMLM_UNIT_CASE(test_holder_ends),
	SMLM_UNIT_CASE(test_told_of_room),
	SMLM_UNIT_CASE(test_no_radio),
	SMLM_UNIT_CASE(test_entry),
	SMLM_UNIT_CASE(test_orders_apart),
	SMLM_UNIT_CASE(test_not_hidden),
	SMLM_UNIT_CASE(test_owes),
	SMLM_UNIT_CASE(test_host_again),
	SMLM_UNIT_CASE(test_listening),
	SMLM_UNIT_CASE(test_stop_refused),
	SMLM_UNIT_CASE(test_orders_behind_listening),
	SMLM_UNIT_CASE(test_heard),
	SMLM_UNIT_CASE(test_voice_pace),
	SMLM_UNIT_CASE(test_text_behind_voice),
	SMLM_UNIT_CASE(test_turns),
	SMLM_UNIT_CASE(test_voice_refused),
	SMLM_UNIT_CASE(test_voice_without_end),
	SMLM_UNIT_CASE(test_host_again_in_voice),
	SMLM_UNIT_CASE(test_holder_of_texts_ends),
	SMLM_UNIT_CASE(test_no_radio_for_both),
	SMLM_UNIT_CASE(test_voice_heard),
	SMLM_UNIT_CASE(test_voice_alone),
	SMLM_UNIT_CASE(test_nobody),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT_OF(cases), argc, argv));
}
