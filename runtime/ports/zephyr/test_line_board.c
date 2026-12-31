/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line on a board: what the writer sends comes back to the reader, over one
 * pad that both halves have with nothing wired, or with SMLM_ZEPHYR_LINE_WIRE over a wire
 * between two contacts.
 *
 * It needs nobody: it says what it finds as lines of text on the board's console, a run
 * behind another, and each run ends with a line that says whether it passed.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "serial_pads.h"
#include "smlm_zephyr.h"
#include "test_line_pad.h"
#include "test_beacon.h"
#include "test_quiet.h"
#include "test_says.h"

enum {
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	DRAIN = SMLM_KINDS_END_Stream_writer_drain,
	DROP = SMLM_KINDS_END_Stream_writer_drop,
	DROP_INPUT = SMLM_KINDS_END_Stream_reader_drop,
	ROOM = SMLM_ZEPHYR_SERIAL_ROOM,
	ROOMS = 5,		/* that are sent at each speed */
	PATTERN = 251,		/* bytes until what is sent is repeated */
	SIDE = 64,		/* the bytes watched on each side of a place */
	ROOM_BAUD = 115200,	/* the speed at which a room takes ROOM_US */
	ROOM_US = 22222,
	LONGEST_US = ROOM_US + ROOM_US / 50,	/* until a room is out and told of */
	OUT_US = ROOM_US + 200,	/* when its last byte has arrived for certain */
	STEPS_US = ROOM_US + 400,
	SLACK = 2,		/* bytes that a count by the clock may be off */
	BEHIND_DROP = 2,	/* bytes that leave behind a holder's drop, at most */
	DROP_US = 1000,		/* many times what those and their report take */
	RESTARTS = 1000,	/* of a holder in the middle of a room */
	GIVEN_UP = 100,		/* engines, with a transfer and without one */
	STRAY = 300,		/* bytes on the line of an engine that is gone */
	TICK_HZ = 32768,
	PAD_IN = SMLM_ZEPHYR_LINE_PAD,
#ifndef SMLM_ZEPHYR_LINE_WIRE
	PAD_OUT = SMLM_ZEPHYR_LINE_PAD,
#else
	PAD_OUT = SMLM_ZEPHYR_LINE_WIRE,
#endif
};

static const smlm_zephyr_serial_pad_t to = {
    .half = { &smlm_zephyr_serial_uart, ROOM }, .pad = PAD_IN };
static const smlm_zephyr_serial_pad_t from = {
    .half = { &smlm_zephyr_serial_uart, ROOM }, .pad = PAD_OUT };

/* The places of the two halves, each its room behind it, and what lies around them. */
static struct {
	uint8_t			before[SIDE];
	smlm_serial_reader_t	half;
	uint8_t			room[ROOM + SMLM_ZEPHYR_LINE_RING];
	uint8_t			after[SIDE];
} reader;
static struct {
	uint8_t			before[SIDE];
	smlm_serial_writer_t	half;
	uint8_t			room[ROOM];
	uint8_t			after[SIDE];
} writer;

/* What has been sent and taken since the halves were configured. */
static uint32_t sent, taken, wrong, lost;

/* The first bytes that were taken, for a turn that cannot say beforehand which come. */
static uint8_t heard[2 * ROOM];

static uint8_t
pattern(uint32_t at)
{
	return ((uint8_t)(at % PATTERN));
}

/* ------------------------------------------------------------------ the line */

static uint32_t
us_since(uint64_t tick)
{
	return ((uint32_t)((smlm_zephyr_now() - tick) * 1000000 / TICK_HZ));
}

static void
wait_us(uint32_t us)
{
	const uint64_t began = smlm_zephyr_now();

	while (us_since(began) < us)
		;
}

/* The line quiet within the time that a room takes at the slowest speed here. */
static bool
falls_quiet(void)
{
	const uint64_t began = smlm_zephyr_now();

	while (!smlm_zephyr_line_quiet())
		if (us_since(began) > 3000000)
			return (smlm_test_fail("not quiet after three seconds", 0));
	return (true);
}

/* The reader, and the writer if it is asked for, for a new engine at this speed. */
static bool
configure(int64_t baud, bool sends)
{
	smlm_zephyr_serial_quiesce();
	if (!falls_quiet())
		return (false);
	__builtin_memset(&reader, 0, sizeof(reader));
	smlm_test_mark(reader.after, SIDE);
	__builtin_memset(&writer, 0, sizeof(writer));
	sent = taken = wrong = lost = 0;
	smlm_zephyr_serial_reader_configure((void *)(uintptr_t)&to,
	    &smlm_zephyr_serial_ready[0], &reader.half, &baud, NULL, DROP_INPUT);
	if (!sends)
		return (true);
	smlm_zephyr_serial_writer_configure((void *)(uintptr_t)&from,
	    &smlm_zephyr_serial_ready[1], &writer.half, &baud, NULL, DRAIN);
#ifndef SMLM_ZEPHYR_LINE_WIRE
	smlm_test_line_join(PAD_IN);
#endif
	return (true);
}

/* Fills the room that the writer has, up to most bytes: false where it has none. */
static bool
send(uint32_t most)
{
	const smlm_scope_t *const scope = &smlm_serial_writer_scopes[SEND];
	smlm_lent_t lent = { 0 };
	uint32_t count;

	if (scope->open(&writer.half, 0, 0, 0, &lent) != 0)
		return (false);
	count = lent.length < most ? lent.length : most;
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = pattern(sent++);
	scope->close(&writer.half, count);
	return (true);
}

/* Takes what has arrived: false where nothing has. */
static bool
take(void)
{
	const smlm_scope_t *const scope = &smlm_serial_reader_scopes[TAKE];
	smlm_lent_t lent = { 0 };
	const uint64_t answer = scope->open(&reader.half, 0, 0, 0, &lent);

	if ((uint32_t)answer == LOST) {
		lost += (uint32_t)(answer >> 32);
		taken += (uint32_t)(answer >> 32);
		return (true);
	}
	if (answer != 0)
		return (false);
	for (uint32_t i = 0; i < lent.length; i++) {
		if (taken < sizeof(heard))
			heard[taken] = lent.bytes[i];
		wrong += lent.bytes[i] != pattern(taken++);
	}
	scope->close(&reader.half, lent.length);
	return (true);
}

/*
 * Takes until nothing came for the time of 50 bytes and two milliseconds: a flow without
 * a pause is told of at each 32 bytes alone, a quarter of a second at the slowest speed.
 */
static void
take_all(uint32_t baud)
{
#ifndef SMLM_ZEPHYR_SEED_WAITS_LESS
	const uint32_t bytes = 50;
#else
	/* Seeded fault: the test gives up while bytes still come. */
	const uint32_t bytes = 20;
#endif
	uint64_t last = smlm_zephyr_now();

	while (us_since(last) < 2000 + bytes * 10000000 / baud)
		if (take())
			last = smlm_zephyr_now();
}

/* ------------------------------------------------------------------ the cases */

/*
 * Five rooms go as fast as the driver takes them.  All that came is taken or told as
 * lost, and what is taken is what was sent.  Without a radio none is lost.
 */
static void
test_speed(uint32_t baud)
{
	const uint32_t all = ROOMS * ROOM;
	/* Twice the time on the wire, and a second. */
	const uint32_t most_us = 1000000 + 2 * all * (10000000 / baud);
	uint64_t began;

	if (!configure(baud, true))
		return;
	began = smlm_zephyr_now();
	while (sent < all && us_since(began) < most_us) {
		(void)send(all - sent);
		(void)take();
	}
	take_all(baud);
	smlm_test_say_number(baud);
	smlm_test_say(" baud, 1280 bytes: taken ");
	smlm_test_say_number(taken - lost);
	smlm_test_say(", told as lost ");
	smlm_test_say_number(lost);
	smlm_test_say(", wrong ");
	smlm_test_say_number(wrong);
	smlm_test_say("\r\n");
	if (sent < all)
		(void)smlm_test_fail("the writer has no room, sent", sent);
	if (taken != sent)
		(void)smlm_test_fail("neither taken nor told as lost", sent - taken);
	if (wrong > 0)
		(void)smlm_test_fail("bytes that were not sent so", wrong);
	if (!smlm_test_is_marked(reader.after, SIDE))
		(void)smlm_test_fail("written behind the ring", 0);
#ifndef SMLM_ZEPHYR_LINE_RADIO
	if (lost > 0)
		(void)smlm_test_fail("bytes lost", lost);
#endif
}

static void
test_speeds(void)
{
	for (uint32_t i = 0; i < smlm_zephyr_serial_speed_counts[0]; i++)
		test_speed((uint32_t)smlm_zephyr_serial_speeds[i].least);
}

/* A room takes ten bits a byte, to within a hundredth, and is told of once it is out. */
static void
test_clock(void)
{
	const volatile uint32_t *const signaled = &smlm_zephyr_serial_ready[1].signaled;
	uint64_t began;
	uint32_t us;

	if (!configure(ROOM_BAUD, true))
		return;
	smlm_zephyr_serial_ready[1].signaled = 0;
	began = smlm_zephyr_now();
	(void)send(ROOM);
	while (*signaled == 0)
		if (us_since(began) > 10 * ROOM_US) {
			(void)smlm_test_fail("a transfer never told of", 0);
			return;
		}
	us = us_since(began);
	smlm_test_say_value("us of 256 bytes at 115200 baud, 22222 by the bits", us);
	if (us < ROOM_US - ROOM_US / 100 || us > LONGEST_US)
		(void)smlm_test_fail("another time of a room", us);
}

/* A writer's holder that ends and drops leaves the byte on the wire, or one more. */
static void
test_dropped(void)
{
	enum { BAUD = 9600 };

	if (!configure(BAUD, true))
		return;
	(void)send(ROOM);
	wait_us(5000);
	smlm_serial_writer_reset(&writer.half, DROP);
	take_all(BAUD);
	smlm_test_say_value("bytes sent until a drop at 5 ms, 9600 baud", taken);
	if (taken < 4 || taken > 7 || lost > 0 || wrong > 0)
		(void)smlm_test_fail("a drop leaves", taken);
}

#ifndef SMLM_ZEPHYR_LINE_RADIO
/*
 * Two bytes and a damaged one behind them are lost together, and the line goes on.  The
 * count says whether the chip counts a damaged byte.  Not beside the radio, whose
 * controller cannot be kept out for as long as a byte by hand takes.
 */
static void
test_damaged(void)
{
	enum { BAUD = 9600 };

	if (!configure(BAUD, false))
		return;
	smlm_test_say_value("the wire, while a start bit was sent by hand, 0 for low",
	    smlm_test_line_damage(PAD_OUT, PAD_IN, BAUD));
	take_all(BAUD);
	smlm_test_say_value("lost of two bytes and a damaged one, 3 if the chip counts it", lost);
	if (taken != lost || lost < 2 || lost > 3)
		(void)smlm_test_fail("a damaged byte told otherwise, taken", taken);
	(void)smlm_test_line_damage(PAD_OUT, PAD_IN, BAUD);
	take_all(BAUD);
	smlm_test_say_value("and once more, behind the receiver's new start", lost);
	if (taken != lost || lost < 4 || lost > 6)
		(void)smlm_test_fail("the line behind a damaged byte, lost", lost);
}
#endif

/* A transfer goes on behind the port's quiescing, and then nothing writes a place. */
static void
test_given_up(void)
{
	if (!configure(ROOM_BAUD, true))
		return;
	(void)send(ROOM);
	wait_us(3000);
	smlm_zephyr_serial_quiesce();
	if (smlm_zephyr_line_quiet())
		(void)smlm_test_fail("quiet with a transfer", 0);
	if (!falls_quiet())
		return;
	smlm_test_mark(&reader, sizeof(reader));
	wait_us(20000);
	if (!smlm_test_is_marked(&reader, sizeof(reader)))
		(void)smlm_test_fail("a place written", 0);
}

#ifndef SMLM_ZEPHYR_LINE_RADIO
/*
 * The cases from here on are judged by the clock or keep the handlers out, so none runs
 * beside the radio.
 */

/*
 * The handlers out for a whole room, twice the ring: every byte of it is taken in its
 * place or told as lost, and so the line goes on.
 */
static void
test_lap(void)
{
	enum { BAUD = 1000000, HANDLERS_OUT_US = 11 * ROOM, AFTERWARDS = 64 };
	uint32_t before, told;

	if (!configure(BAUD, true))
		return;
	before = smlm_zephyr_line_lock();
	(void)send(ROOM);
	wait_us(HANDLERS_OUT_US);
	smlm_zephyr_line_unlock(before);
	take_all(BAUD);
	smlm_test_say_value("lost of 256 bytes with the handlers out", lost);
	if (lost == 0)
		(void)smlm_test_fail("a lap, of which nobody was told", 0);
	if (taken != sent)
		(void)smlm_test_fail("a lap, neither taken nor told as lost", sent - taken);
	if (wrong > 0)
		(void)smlm_test_fail("a lap, bytes out of their place", wrong);
	told = lost;
	(void)send(AFTERWARDS);
	take_all(BAUD);
	if (taken != sent || lost != told || wrong > 0)
		(void)smlm_test_fail("behind a lap, bytes taken of 64",
		    taken - (sent - AFTERWARDS));
}

/* What the turns of a test came to at most. */
typedef struct most {
	uint32_t	us;
	uint32_t	tail;
} most_t;

static uint32_t
greater(uint32_t a, uint32_t b)
{
	return (a > b ? a : b);
}

/* A room that the writer takes whole, as it does where nothing of another is left. */
static bool
send_room(void)
{
	const uint32_t before = sent;

	return (send(ROOM) && sent - before == ROOM);
}

/* Whether count bytes that were heard, from the one at on, are those numbered from first. */
static bool
heard_are(uint32_t at, uint32_t first, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		if (heard[at + i] != pattern(first + i))
			return (false);
	return (true);
}

/*
 * Whether the tail bytes that were heard in front of the room numbered from own on are
 * those that the holder before still had to send as it ended, by the clock.  More of them
 * are bytes that had arrived for that holder.  Of a room that was drained they are all the
 * rest, and of one that was dropped the first of the rest.  The clock's word is off by
 * slack bytes at most.
 */
static bool
is_due(uint32_t tail, uint32_t own, uint32_t unsent, uint32_t slack, uint32_t end)
{
	const uint32_t least = unsent > slack ? unsent - slack : 0;

	if (end == DRAIN)
		return (tail >= least && tail <= unsent + slack &&
		    heard_are(0, own - tail, tail));
	if (tail > BEHIND_DROP)
		return (false);
	for (uint32_t rest = greater(least, tail); rest <= unsent + slack; rest++)
		if (heard_are(0, own - rest, tail))
			return (true);
	return (false);
}

/*
 * Holders of both halves that end so long into a room, and the next that send at once.
 * The bytes are numbered on from one to the next, so no two rooms are alike.
 */
static bool
restart(uint32_t after_us, uint32_t end, most_t *most)
{
	const uint32_t longest = end == DROP ? DROP_US : LONGEST_US;
	uint64_t began;
	uint32_t own, tail, unsent, slack, us;

	if (!send_room())
		return (smlm_test_fail("no room for the first holder", 0));
	began = smlm_zephyr_now();
	wait_us(after_us);
	us = us_since(began);
	unsent = us < ROOM_US ? ROOM - us * ROOM / ROOM_US : 0;
	slack = us < OUT_US ? SLACK : 0;
	began = smlm_zephyr_now();
	smlm_serial_writer_reset(&writer.half, end);
	smlm_serial_reader_reset(&reader.half, DROP_INPUT);
	taken = lost = 0;
	own = sent;
	do {
		(void)take();
		us = us_since(began);
		if (us > longest)
			return (smlm_test_fail("busy for too long, us", us));
	} while (!send(ROOM));
	take_all(ROOM_BAUD);
	if (sent != own + ROOM)
		return (smlm_test_fail("no whole room for the next, but", sent - own));
	if (lost > 0)
		return (smlm_test_fail("a loss told to the next", lost));
	if (taken < ROOM || taken > sizeof(heard))
		return (smlm_test_fail("bytes heard by the next", taken));
	tail = taken - ROOM;
	if (!is_due(tail, own, unsent, slack, end)) {
		smlm_test_say_value("unsent by the clock", unsent);
		return (smlm_test_fail("another tail than what was unsent", tail));
	}
	if (!heard_are(tail, own, ROOM))
		return (smlm_test_fail("the next holder's bytes out of order", tail));
	most->us = greater(most->us, us);
	most->tail = greater(most->tail, tail);
	return (true);
}

static void
test_restarts(void)
{
	most_t drained = { 0 }, dropped = { 0 };

	if (!configure(ROOM_BAUD, true))
		return;
	for (uint32_t i = 0; i < RESTARTS; i++) {
		/* Each step twice, once for either end. */
		const uint32_t after = i / 2 * STEPS_US / (RESTARTS / 2 - 1);
		const bool drops = i % 2 != 0;

		if (!restart(after, drops ? DROP : DRAIN, drops ? &dropped : &drained)) {
			smlm_test_say_value(drops ? "a drop, us into its room" :
			    "a drain, us into its room", after);
			return;
		}
	}
	smlm_test_say_value("holders restarted", RESTARTS);
	smlm_test_say_value("us busy behind a drain, at most", drained.us);
	smlm_test_say_value("us busy behind a drop, at most", dropped.us);
	smlm_test_say_value("bytes behind a drain, at most", drained.tail);
	smlm_test_say_value("bytes behind a drop, at most", dropped.tail);
}

/*
 * An engine given up so long into a room, or with a reader alone.  Behind the quiet its
 * memory is another's, whatever the line does.
 */
static bool
give_up(uint32_t after_us, uint32_t end, bool transfer, most_t *most)
{
	uint64_t began;
	uint32_t us;

	if (!configure(ROOM_BAUD, transfer))
		return (false);
	if (transfer && !send_room())
		return (smlm_test_fail("no room for a transfer", 0));
	wait_us(after_us);
	began = smlm_zephyr_now();
	if (transfer)
		smlm_serial_writer_reset(&writer.half, end);
	smlm_serial_reader_reset(&reader.half, DROP_INPUT);
	smlm_zephyr_serial_quiesce();
	if (!smlm_test_told_quiet(smlm_zephyr_line_quiet))
		return (smlm_test_fail("no doorbell for the quiet", 0));
	us = us_since(began);
	if (us > LONGEST_US)
		return (smlm_test_fail("quiet too late, us", us));
	most->us = greater(most->us, us);
	smlm_test_mark(&reader, sizeof(reader));
	smlm_test_mark(&writer, sizeof(writer));
	if (smlm_test_line_strays(PAD_OUT, PAD_IN, STRAY, ROOM_BAUD) != 0)
		return (smlm_test_fail("a line that does not change", 0));
	if (!smlm_test_is_marked(&reader, sizeof(reader)))
		return (smlm_test_fail("the reader's place written behind the quiet", 0));
	if (!smlm_test_is_marked(&writer, sizeof(writer)))
		return (smlm_test_fail("the writer's place written behind the quiet", 0));
	if (!smlm_zephyr_line_quiet())
		return (smlm_test_fail("quiet no more", 0));
	return (true);
}

static void
test_given_up_anywhere(void)
{
	most_t most = { 0 };

	for (uint32_t i = 0; i < 2 * GIVEN_UP; i++) {
		const uint32_t after = i / 2 * STEPS_US / (GIVEN_UP - 1);
		const bool transfer = i % 2 == 0;

		if (!give_up(after, i / 2 % 2 == 0 ? DRAIN : DROP, transfer, &most)) {
			smlm_test_say_value(transfer ? "with a transfer, us into its room" :
			    "with a reader alone, us", after);
			return;
		}
	}
	smlm_test_say_value("engines given up", 2 * GIVEN_UP);
	smlm_test_say_value("us until the quiet, at most", most.us);
}
#endif

/* The firmware ends here and the chip halts, so nothing is said behind this line. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)smlm_test_fail("a fatal error, by Zephyr's number", fault->reason);
}

void
smlm_zephyr_main(void)
{
	smlm_test_beacon();
	for (uint32_t run = 1;; run++) {
		wait_us(3000000);
		smlm_test_say("\r\nserial line, " SMLM_ZEPHYR_LINE_SAYS ", run ");
		smlm_test_say_number(run);
		smlm_test_say("\r\n");
		smlm_test_failures = 0;
		test_clock();
		test_dropped();
		test_given_up();
#ifndef SMLM_ZEPHYR_LINE_RADIO
		test_damaged();
#endif
		test_speeds();
#ifndef SMLM_ZEPHYR_LINE_RADIO
		test_lap();
		test_restarts();
		test_given_up_anywhere();
#endif
		smlm_zephyr_serial_quiesce();
		smlm_test_say(smlm_test_failures == 0 ? "serial line: PASSED\r\n" :
		    "serial line: FAILED\r\n");
	}
}
