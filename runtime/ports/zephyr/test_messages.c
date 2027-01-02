/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Messages between two boards, by hand and counted.  A press of the button sends a
 * heart, and who hears one lights up.  A byte on the console does what a hand could and
 * more (commands below), and each second has a line of what the radio did and of what it
 * kept from this thread, which is the engine's and never sleeps.
 *
 * That time is found by reading the chip's fastest counter without a pause: between two readings
 * that lie further apart than the loop takes, something else ran.  The time between two
 * rows of a picture is the piece of work that a program with a picture has.
 */

#include "bluetooth.h"
#include "board_messages.h"
#include "test_message_pad.h"
#include "test_says.h"

enum {
	GROUP = 7,
	ROW_US = 3000,
	ROWS_OF_FIFTY = 50000 / ROW_US,
	STEADY_ROWS = 5,		/* that a button is down before it counts */
	SHOWN_MS = 1000,
	RUN_MESSAGES = 300,		/* at a fifth of a second each, a minute */
	PACE_PACKETS = 1000,
	FIFTY_MS_UNITS = 80,		/* of 625 us */
};

static const char commands[] =
    "h heart  1-9 so many runs of 300 hearts, a minute each  t a heart each second\r\n"
    "p 1000 full packets, each once, as fast as they go  s stop sending  z counts from 0\r\n"
    "listening: a always  b half of each 50 ms  c a quarter  d never\r\n"
    "its bound: e as the firmware has it  f none\r\n"
    "v lets a phone connect, for the time of the radio's turn\r\n";

/* What is to be sent: so many hearts, or full packets that go out once. */
static struct {
	uint32_t	asked;		/* handed to the radio since counts began */
	uint32_t	left;
	bool		once;
	bool		ticks;
	bool		runs;		/* and is told when it ends */
	uint64_t	began;
	uint32_t	packets;	/* that were told to have gone out, at the last look */
	uint64_t	packet_at;	/* and when that count last grew */
	uint32_t	gap;		/* the longest wait between two looks at which it grew */
} sending;

static smlm_board_messages_t place;
static smlm_ready_t ready;

static uint32_t heard_hearts;
static uint32_t listens_percent = 100;
static bool is_bounded = true;
static smlm_messages_counts_t zero;	/* the radio's counts where ours began */

static smlm_test_light_t light;
static uint64_t dark_at;

/* What was kept from this thread, in ticks, in a second and in a minute. */
typedef struct kept {
	uint64_t	seen, lost;
	uint32_t	piece, row, fifty;
	uint32_t	own;	/* the firmware's longest work between two rows */
} kept_t;

static kept_t second, minute;
static uint32_t minute_seconds;

/* ---- the time that is kept from this thread ---- */

static void
see_most(uint32_t *most, uint32_t value)
{
	if (value > *most)
		*most = value;
}

static void
note_row(uint32_t seen, uint32_t lost, uint32_t piece)
{
	static uint32_t fifty, rows;

	second.seen += seen;
	second.lost += lost;
	see_most(&second.piece, piece);
	see_most(&second.row, lost);
	fifty += lost;
	if (++rows == ROWS_OF_FIFTY) {
		see_most(&second.fifty, fifty);
		fifty = rows = 0;
	}
}

/*
 * Reads the counter for a whole row, behind the firmware's own work, which began at the
 * given tick.  What another thread takes within that work is not told apart from it and is
 * in none of the sums: the longest such work says whether one did.
 */
static void
watch_row(uint32_t began)
{
	const uint32_t row = ROW_US * smlm_test_ticks_in_us();
	/* More than the loop takes between two readings, and less than any handler. */
	const uint32_t unbroken = smlm_test_ticks_in_us();
	const uint32_t from = smlm_test_ticks();
	uint32_t last = from, lost = 0, piece = 0;

	do {
		const uint32_t now = smlm_test_ticks();
		const uint32_t between = now - last;

		last = now;
		if (between > unbroken) {
			lost += between;
			see_most(&piece, between);
		}
	} while (last - from < row);
	see_most(&second.own, from - began);
	note_row(last - from, lost, piece);
}

/* ---- sending and hearing ---- */

static void
show(smlm_test_light_t what)
{
	light = what;
	dark_at = smlm_zephyr_uptime_ms() + SHOWN_MS;
}

static bool
send_one(bool once)
{
	static const char heart[] = "heart";
	const uint32_t bytes = once ? SMLM_BLUETOOTH_MESSAGE_CONTENT_BYTES : sizeof(heart) - 1;
	smlm_lent_t lent;

	if (!smlm_messages_lend_room(&place.messages, &lent))
		return (false);
	lent.room[0] = SMLM_BLUETOOTH_MESSAGE_FORM_TEXT;
	for (uint32_t i = 0; i < bytes; i++)
		lent.room[1 + i] = (uint8_t)heart[i % (sizeof(heart) - 1)];
	(once ? smlm_messages_accept_once : smlm_messages_accept)(&place.messages, 1 + bytes);
	sending.asked++;
	return (true);
}

static void
send_by_hand(void)
{
	if (!send_one(false))
		smlm_test_say("two hearts are on their way, this one is dropped\r\n");
	else if (light != SMLM_TEST_HEARD)
		show(SMLM_TEST_SENT);
}

static void
begin_sending(uint32_t count, bool once)
{
	sending.left = count;
	sending.once = once;
	sending.runs = true;
	sending.began = sending.packet_at = smlm_zephyr_uptime_ms();
	sending.gap = 0;
}

/* Once in each row, so a gap is right to some 3 ms. */
static void
watch_gaps(void)
{
	const uint32_t packets = smlm_messages_count().packets;
	const uint64_t now = smlm_zephyr_uptime_ms();

	if (packets == sending.packets)
		return;
	if (sending.runs)
		see_most(&sending.gap, (uint32_t)(now - sending.packet_at));
	sending.packets = packets;
	sending.packet_at = now;
}

static void
go_on_sending(void)
{
	smlm_messages_counts_t counts;

	while (sending.left > 0 && send_one(sending.once))
		sending.left--;
	if (!sending.runs || sending.left > 0)
		return;
	counts = smlm_messages_count();
	if (counts.sent - zero.sent + counts.given_up - zero.given_up < sending.asked)
		return;
	sending.runs = false;
	smlm_test_say_value("the sending has ended, milliseconds",
	    (uint32_t)(smlm_zephyr_uptime_ms() - sending.began));
	smlm_test_say_value("the longest gap between two packets, milliseconds",
	    sending.gap);
}

static void
hear(void)
{
	smlm_lent_t lent;

	while (smlm_messages_lend_oldest(&place.messages, &lent)) {
		smlm_messages_taken(&place.messages, 0);
		heard_hearts++;
		show(SMLM_TEST_HEARD);
	}
}

/* ---- the console ---- */

static void
count_from_zero(void)
{
	const smlm_messages_counts_t now = smlm_messages_count();

	/* What waits to be sent counts as asked for, since it is sent from here on. */
	sending.asked -= now.sent - zero.sent + now.given_up - zero.given_up;
	zero = now;
	sending.left = 0;
	sending.runs = false;
	heard_hearts = 0;
	minute = second = (kept_t){ 0 };
	minute_seconds = 0;
}

static void
listen(uint32_t percent)
{
	listens_percent = percent;
	if (percent == 100)
		smlm_messages_listen(SMLM_BLUETOOTH_LISTEN_INTERVAL,
		    SMLM_BLUETOOTH_LISTEN_INTERVAL, is_bounded);
	else
		smlm_messages_listen(FIFTY_MS_UNITS,
		    (uint16_t)(FIFTY_MS_UNITS * percent / 100), is_bounded);
}

static void
obey(int32_t typed)
{
	if (typed >= '1' && typed <= '9') {
		begin_sending(RUN_MESSAGES * (uint32_t)(typed - '0'), false);
		return;
	}
	switch (typed) {
	case 'h':
		send_by_hand();
		break;
	case 't':
		sending.ticks = !sending.ticks;
		break;
	case 'p':
		begin_sending(PACE_PACKETS, true);
		break;
	case 's':
		sending.left = 0;
		sending.ticks = false;
		break;
	case 'z':
		count_from_zero();
		break;
	case 'v':
		smlm_test_offer();
		break;
	case 'a':
		listen(100);
		break;
	case 'b':
		listen(50);
		break;
	case 'c':
		listen(25);
		break;
	case 'd':
		listen(0);
		break;
	case 'e':
	case 'f':
		is_bounded = typed == 'e';
		listen(listens_percent);
		break;
	default:
		smlm_test_say(commands);
		break;
	}
}

static void
say_field(const char *name, uint32_t value)
{
	smlm_test_say(name);
	smlm_test_say_number(value);
}

static void
say_kept(const kept_t *kept)
{
	const uint32_t us = smlm_test_ticks_in_us();
	const uint32_t part = kept->seen == 0 ? 0 :
	    (uint32_t)(kept->lost * 10000 / kept->seen);

	say_field(" lost=", part / 100);
	smlm_test_say(part % 100 < 10 ? ".0" : ".");
	smlm_test_say_number(part % 100);
	say_field("% piece=", kept->piece / us);
	say_field("us row=", kept->row / us);
	say_field("us fifty=", kept->fifty / us);
	say_field("us own=", kept->own / us);
	smlm_test_say("us");
}

static void
say_second(uint32_t seconds)
{
	const smlm_messages_counts_t now = smlm_messages_count();
	uint32_t fates[SMLM_MESSAGE_FATES];

	for (uint32_t i = 0; i < SMLM_MESSAGE_FATES; i++)
		fates[i] = now.fates[i] - zero.fates[i];
	say_field("t=", seconds);
	say_field(" out: asked=", sending.asked);
	say_field(" sent=", now.sent - zero.sent);
	say_field(" packets=", now.packets - zero.packets);
	say_field(" refused=", now.refused - zero.refused);
	say_field(" untold=", now.untold - zero.untold);
	say_field(" gaveup=", now.given_up - zero.given_up);
	say_field(" in: heard=", heard_hearts);
	say_field(" packets=", fates[SMLM_MESSAGE_NEW] + fates[SMLM_MESSAGE_REPEAT] +
	    fates[SMLM_MESSAGE_NO_ROOM]);
	say_field(" full=", fates[SMLM_MESSAGE_NO_ROOM]);
	say_field(" group=", fates[SMLM_MESSAGE_OTHER_GROUP]);
	say_field(" others=", fates[SMLM_MESSAGE_NONE]);
	say_field(" older=", now.older - zero.older);
	say_field(" kept: listens=", listens_percent);
	smlm_test_say(is_bounded ? "% bounded stops=" : "% unbounded stops=");
	smlm_test_say_number(now.stops - zero.stops);
	say_kept(&second);
	say_field(" turn=", smlm_test_turn_us());
	say_field("/", smlm_test_turn_most_us());
	smlm_test_say("\r\n");
}

static void
end_second(void)
{
	static uint32_t seconds;

	say_second(++seconds);
	minute.seen += second.seen;
	minute.lost += second.lost;
	see_most(&minute.piece, second.piece);
	see_most(&minute.row, second.row);
	see_most(&minute.fifty, second.fifty);
	see_most(&minute.own, second.own);
	second = (kept_t){ 0 };
	if (++minute_seconds == 60) {
		say_field("MINUTE, listens=", listens_percent);
		smlm_test_say(is_bounded ? "% bounded" : "% unbounded");
		say_kept(&minute);
		smlm_test_say("\r\n");
		minute = (kept_t){ 0 };
		minute_seconds = 0;
	}
	if (smlm_test_offer_refused())
		smlm_test_say("no: a phone is connected, or Bluetooth is not on yet\r\n");
	if (sending.ticks)
		send_by_hand();
}

/* ---- the test ---- */

static void
look_at_button(void)
{
	static uint32_t down;

	if (!smlm_test_button_down())
		down = 0;
	else if (down < STEADY_ROWS && ++down == STEADY_ROWS)
		send_by_hand();
}

/* The firmware ends here and the chip halts. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	smlm_test_say_at_once();
	(void)smlm_test_fail("a fatal error, by Zephyr's number", fault->reason);
}

void
smlm_zephyr_main(void)
{
	uint64_t second_ends;

	smlm_test_pad_ready();
	smlm_test_say("\r\nmessages, " SMLM_ZEPHYR_MESSAGES_SAYS "\r\n");
	smlm_test_say(commands);
	smlm_messages_hold(&place, &ready, GROUP);
	smlm_bluetooth_start();
	second_ends = smlm_zephyr_uptime_ms() + 1000;
	for (;;) {
		const uint32_t began = smlm_test_ticks();
		const uint64_t now = smlm_zephyr_uptime_ms();
		const int32_t typed = smlm_test_typed();

		if (typed >= 0)
			obey(typed);
		look_at_button();
		hear();
		watch_gaps();
		go_on_sending();
		if (now >= dark_at)
			light = SMLM_TEST_DARK;
		smlm_test_show(light);
		if (now >= second_ends) {
			end_second();
			second_ends += 1000;
		}
		smlm_test_say_some();
		watch_row(began);
	}
}
