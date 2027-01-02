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
	STARTS_MOST = 64,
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
	uint32_t	start_count;
	uint32_t	number;			/* of the data that was laid */
	uint16_t	interval, window;
	uint32_t	chance;
	int32_t		locks;
} radio;

static smlm_board_messages_t	place;
static smlm_ready_t		ready;
static const smlm_device_t	entry = SMLM_MESSAGES_ENTRY(0);
static const int64_t		parameters[] = {
	[SMLM_KINDS_PARAMETER_Packet_messages_group] = GROUP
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
	return (true);
}

bool
smlm_zephyr_messages_start(void)
{
	if (radio.refuses_starts || radio.start_count == STARTS_MOST)
		return (false);
	note_order();
	radio.numbers[radio.start_count] = radio.number;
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

	if (!smlm_messages_lend_room(&place.messages, &lent))
		return (false);
	memcpy(lent.room, said, sizeof(said) - 1);
	(once ? smlm_messages_accept_once : smlm_messages_accept)(&place.messages,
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
	smlm_messages_reset(&place.messages, smlm_messages_ends[0]);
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
		SMLM_CHECK(unit, smlm_messages_lend_oldest(&place.messages, &lent));
		smlm_messages_taken(&place.messages, 0);
	}
	SMLM_CHECK(unit, !smlm_messages_lend_oldest(&place.messages, &lent));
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
	SMLM_UNIT_CASE(test_nobody),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT_OF(cases), argc, argv));
}
