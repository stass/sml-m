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
	LEFT = 0xa5,
	GUARD = 16,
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

static struct {
	smlm_serial_reader_t	half;
	uint8_t			room[ROOM + SMLM_ZEPHYR_LINE_RING];
	uint8_t			behind[GUARD];	/* the controller leaves it */
} reader;
static struct {
	smlm_serial_writer_t	half;
	uint8_t			room[ROOM];
} writer;

/* What has been sent and taken since the halves were configured. */
static uint32_t sent, taken, wrong, lost;

/* What went wrong in this run, which goes on behind it. */
static uint32_t failures;

/* ------------------------------------------------------------- what is said */

static void
say(const char *text)
{
	while (*text != '\0')
		smlm_zephyr_put(*text++);
}

static void
say_number(uint32_t number)
{
	char digits[10];
	uint32_t count = 0;

	do {
		digits[count++] = (char)('0' + number % 10);
		number /= 10;
	} while (number > 0);
	while (count > 0)
		smlm_zephyr_put(digits[--count]);
}

static void
say_value(const char *name, uint32_t value)
{
	say(name);
	say(": ");
	say_number(value);
	say("\r\n");
}

static bool
fail(const char *what, uint32_t value)
{
	failures++;
	say("FAILED, ");
	say_value(what, value);
	return (false);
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
			return (fail("not quiet after three seconds", 0));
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
	__builtin_memset(reader.behind, LEFT, GUARD);
	__builtin_memset(&writer, 0, sizeof(writer));
	sent = taken = wrong = lost = 0;
	smlm_zephyr_serial_reader_configure((void *)(uintptr_t)&to,
	    &smlm_zephyr_serial_ready[0], &reader, &baud, NULL, DROP_INPUT);
	if (!sends)
		return (true);
	smlm_zephyr_serial_writer_configure((void *)(uintptr_t)&from,
	    &smlm_zephyr_serial_ready[1], &writer, &baud, NULL, DRAIN);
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

	if (scope->open(&writer, 0, 0, 0, &lent) != 0)
		return (false);
	count = lent.length < most ? lent.length : most;
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)(sent++ % PATTERN);
	scope->close(&writer, count);
	return (true);
}

/* Takes what has arrived: false where nothing has. */
static bool
take(void)
{
	const smlm_scope_t *const scope = &smlm_serial_reader_scopes[TAKE];
	smlm_lent_t lent = { 0 };
	const uint64_t answer = scope->open(&reader, 0, 0, 0, &lent);

	if ((uint32_t)answer == LOST) {
		lost += (uint32_t)(answer >> 32);
		taken += (uint32_t)(answer >> 32);
		return (true);
	}
	if (answer != 0)
		return (false);
	for (uint32_t i = 0; i < lent.length; i++)
		wrong += lent.bytes[i] != (uint8_t)(taken++ % PATTERN);
	scope->close(&reader, lent.length);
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
	say_number(baud);
	say(" baud, 1280 bytes: taken ");
	say_number(taken - lost);
	say(", told as lost ");
	say_number(lost);
	say(", wrong ");
	say_number(wrong);
	say("\r\n");
	if (sent < all)
		(void)fail("the writer has no room, sent", sent);
	if (taken != sent)
		(void)fail("neither taken nor told as lost", sent - taken);
	if (wrong > 0)
		(void)fail("bytes that were not sent so", wrong);
	for (uint32_t b = 0; b < GUARD; b++)
		if (reader.behind[b] != LEFT) {
			(void)fail("written behind the ring, at", b);
			break;
		}
#ifndef SMLM_ZEPHYR_LINE_RADIO
	if (lost > 0)
		(void)fail("bytes lost", lost);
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
	enum { BAUD = 115200, DUE_US = 22222 };
	const volatile uint32_t *const signaled = &smlm_zephyr_serial_ready[1].signaled;
	uint64_t began;
	uint32_t us;

	if (!configure(BAUD, true))
		return;
	smlm_zephyr_serial_ready[1].signaled = 0;
	began = smlm_zephyr_now();
	(void)send(ROOM);
	while (*signaled == 0)
		if (us_since(began) > 10 * DUE_US) {
			(void)fail("a transfer never told of", 0);
			return;
		}
	us = us_since(began);
	say_value("us of 256 bytes at 115200 baud, 22222 by the bits", us);
	if (us < DUE_US - DUE_US / 100 || us > DUE_US + DUE_US / 50)
		(void)fail("another time of a room", us);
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
	smlm_serial_writer_reset(&writer, DROP);
	take_all(BAUD);
	say_value("bytes sent until a drop at 5 ms, 9600 baud", taken);
	if (taken < 4 || taken > 7 || lost > 0 || wrong > 0)
		(void)fail("a drop leaves", taken);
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
	say_value("the wire, while a start bit was sent by hand, 0 for low",
	    smlm_test_line_damage(PAD_OUT, PAD_IN, BAUD));
	take_all(BAUD);
	say_value("lost of two bytes and a damaged one, 3 if the chip counts it", lost);
	if (taken != lost || lost < 2 || lost > 3)
		(void)fail("a damaged byte told otherwise, taken", taken);
	(void)smlm_test_line_damage(PAD_OUT, PAD_IN, BAUD);
	take_all(BAUD);
	say_value("and once more, behind the receiver's new start", lost);
	if (taken != lost || lost < 4 || lost > 6)
		(void)fail("the line behind a damaged byte, lost", lost);
}
#endif

/* A transfer goes on behind the port's quiescing, and then nothing writes a place. */
static void
test_given_up(void)
{
	enum { BAUD = 115200 };
	const uint8_t *const place = (const uint8_t *)&reader;

	if (!configure(BAUD, true))
		return;
	(void)send(ROOM);
	wait_us(3000);
	smlm_zephyr_serial_quiesce();
	if (smlm_zephyr_line_quiet())
		(void)fail("quiet with a transfer", 0);
	if (!falls_quiet())
		return;
	__builtin_memset(&reader, LEFT, sizeof(reader));
	wait_us(20000);
	for (uint32_t i = 0; i < sizeof(reader); i++)
		if (place[i] != LEFT) {
			(void)fail("a place written at", i);
			return;
		}
}

/* The firmware ends here and the chip halts, so nothing is said behind this line. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)fail("a fatal error, by Zephyr's number", fault->reason);
}

void
smlm_zephyr_main(void)
{
	smlm_test_line_radio();
	for (uint32_t run = 1;; run++) {
		wait_us(3000000);
		say("\r\nserial line, " SMLM_ZEPHYR_LINE_SAYS ", run ");
		say_number(run);
		say("\r\n");
		failures = 0;
		test_clock();
		test_dropped();
		test_given_up();
#ifndef SMLM_ZEPHYR_LINE_RADIO
		test_damaged();
#endif
		test_speeds();
		smlm_zephyr_serial_quiesce();
		say(failures == 0 ? "serial line: PASSED\r\n" :
		    "serial line: FAILED\r\n");
	}
}
