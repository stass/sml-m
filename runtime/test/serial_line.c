/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a serial line (ports/serial) over a UART that the test plays: the
 * cases of every stream's driver, and what they leave open.  That is what the UART
 * itself loses or still holds, an interrupt at each moment at which the driver lets
 * one in, and the copies.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "counted_move.h"
#include "serial.h"
#include "stream_cases.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	EMPTY = SMLM_KINDS_ERROR_Stream_reader_take_Empty,
	BUSY = SMLM_KINDS_ERROR_Stream_writer_send_Busy,
	DRAIN = SMLM_KINDS_END_Stream_writer_drain,
};

/* ----------------------------------------------------------- the UART */

/* The bytes that the UART has beyond its driver's reach once a transfer runs. */
enum { AHEAD = 3 };

static smlm_ready_t reader_ready;
static smlm_ready_t writer_ready;

/*
 * The UART: the transfer that it has, the bytes that it has received and not handed
 * over, and what it breaks of the terms that the
 * driver is held to.  interrupt, unless null, is run whenever the driver lets the
 * UART's contexts in, at its lock.
 */
static struct {
	const uint8_t	*next;
	uint32_t	 left;
	uint32_t	 starts;
	uint32_t	 waiting;	/* bytes received */
	uint8_t		 received;	/* one that waits by itself */
	uint32_t	 listens_at;	/* the speed of each half */
	uint32_t	 sends_at;
	uint32_t	 depth;		/* locks held */
	uint32_t	 broken;	/* the terms broken */
	bool		 inside;	/* the interrupt's code runs */
	void		(*interrupt)(void);
} uart;

/* The UART's interrupt comes, unless one of its contexts has the driver. */
static void
interrupt_comes(void)
{
	if (uart.interrupt == NULL || uart.depth > 0 || uart.inside)
		return;
	uart.inside = true;
	uart.interrupt();
	uart.inside = false;
}

static uint32_t
lock(void)
{
	interrupt_comes();
	return (uart.depth++);
}

static void
unlock(uint32_t before)
{
	uart.depth--;
	uart.broken += uart.depth != before;
}

static void
listen(smlm_serial_reader_t *reader, uint32_t baud)
{
	(void)reader;
	uart.listens_at = baud;
}

static void
discard(smlm_serial_reader_t *reader)
{
	(void)reader;
	uart.broken += uart.depth == 0;
	uart.waiting = 0;
}

static void
open_line(smlm_serial_writer_t *writer, uint32_t baud)
{
	(void)writer;
	uart.sends_at = baud;
	uart.left = 0;
}

static void
start(smlm_serial_writer_t *writer, const uint8_t *bytes, uint32_t count)
{
	(void)writer;
	uart.broken += uart.depth == 0 || uart.left > 0 || count == 0;
	uart.next = bytes;
	uart.left = count;
	uart.starts++;
}

static void
stop(smlm_serial_writer_t *writer)
{
	(void)writer;
	uart.broken += uart.depth == 0 || uart.left == 0;
	if (uart.left > AHEAD)
		uart.left = AHEAD;
}

static const smlm_serial_uart_t functions = { .listen = listen,
	.discard = discard, .open = open_line, .start = start, .stop = stop, .lock = lock,
	.unlock = unlock };

/* The state of the two entries, with the bytes of a room that a test sets. */
static smlm_serial_half_t half = { .uart = &functions };

/* The values that a half is configured with, which a test sets too. */
static int64_t speed[] = { SMLM_KINDS_DEFAULT_Stream_reader_baud };

/* The storage of each half's place, with the most room. */
static struct {
	smlm_serial_reader_t	half;
	uint8_t			room[STREAM_ROOM_MOST];
} reader_place;
static struct {
	smlm_serial_writer_t	half;
	uint8_t			room[STREAM_ROOM_MOST];
} writer_place;
static smlm_serial_reader_t *const reader = &reader_place.half;
static smlm_serial_writer_t *const writer = &writer_place.half;

static const smlm_device_t reader_device = {
	.calls = smlm_serial_reader_calls, .scopes = smlm_serial_reader_scopes,
	.reset = smlm_serial_reader_reset,
	.configure = smlm_serial_reader_configure, .state = &half,
	.ready = &reader_ready };
static const smlm_device_t writer_device = {
	.calls = smlm_serial_writer_calls, .scopes = smlm_serial_writer_scopes,
	.reset = smlm_serial_writer_reset,
	.configure = smlm_serial_writer_configure, .state = &half,
	.ready = &writer_ready };

/* Up to most bytes leave the UART, whose driver is told of a transfer's end. */
static uint32_t
send(void *hardware, uint8_t *bytes, uint32_t most)
{
	uint32_t count = 0;

	(void)hardware;
	while (count < most && uart.left > 0) {
		bytes[count++] = *uart.next++;
		if (--uart.left == 0)
			smlm_serial_sent(writer);
	}
	return (count);
}

/* ------------------------------------------- the cases of every stream */

static void
renew_reader(void *hardware, uint32_t end)
{
	(void)hardware;
	reader_ready.signaled = 0;
	memset(&reader_place, 0, sizeof(reader_place));
	reader_device.configure(reader_device.state, reader_device.ready,
	    &reader_place, speed, NULL, end);
}

static void
renew_writer(void *hardware, uint32_t end)
{
	(void)hardware;
	writer_ready.signaled = 0;
	memset(&writer_place, 0, sizeof(writer_place));
	writer_device.configure(writer_device.state, writer_device.ready,
	    &writer_place, speed, NULL, end);
}

static void
arrive(void *hardware, const uint8_t *bytes, uint32_t count)
{
	(void)hardware;
	smlm_serial_arrived(reader, bytes, count);
}

static void
reach(void *hardware, uint8_t byte)
{
	(void)hardware;
	uart.waiting = 1;
	uart.received = byte;
}

static void
lose_one(void *hardware)
{
	(void)hardware;
	smlm_serial_missed(reader, 1);
}

/* The byte that reached the UART and that nothing discarded is handed over. */
static void
hand_over(void *hardware)
{
	(void)hardware;
	if (uart.waiting == 0)
		return;
	uart.waiting = 0;
	smlm_serial_arrived(reader, &uart.received, 1);
}

/* What a reset leaves, the UART does as its bytes go out. */
static void
settle(void *hardware)
{
	(void)hardware;
}

static void
run_cases(smlm_unit_t *unit, const smlm_stream_t *stream,
    const smlm_stream_case_t *cases, uint32_t count)
{
	for (uint32_t c = 0; c < count; c++)
		for (uint32_t seed = 1; seed <= 20; seed++) {
			const uint32_t line = cases[c].run(stream, seed);

			if (line != 0)
				smlm_unit_fail(unit, "stream_cases.c", (int)line,
				    cases[c].name);
			SMLM_CHECK_EQ(unit, uart.broken, 0);
			SMLM_CHECK_EQ(unit, uart.depth, 0);
		}
}

static const uint32_t rooms[] = { STREAM_ROOM_LEAST, 13, STREAM_ROOM_MOST };

/* Each half as a stream under test, from now on with this room. */
static smlm_stream_t
reads_with(uint32_t room)
{
	half.size = room;
	return ((smlm_stream_t){ .device = &reader_device, .state = reader,
	    .room = room, .renew = renew_reader, .settle = hand_over,
	    .arrive = arrive, .lose = lose_one, .reach = reach });
}

static smlm_stream_t
sends_with(uint32_t room)
{
	half.size = room;
	return ((smlm_stream_t){ .device = &writer_device, .state = writer,
	    .room = room, .renew = renew_writer, .settle = settle,
	    .send = send });
}

static void
test_reader_cases(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(rooms); i++) {
		const smlm_stream_t reads = reads_with(rooms[i]);

		run_cases(unit, &reads, smlm_reader_cases, SMLM_READER_CASES);
	}
}

static void
test_writer_cases(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(rooms); i++) {
		const smlm_stream_t sends = sends_with(rooms[i]);

		run_cases(unit, &sends, smlm_writer_cases, SMLM_WRITER_CASES);
	}
}

static void
test_line_cases(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(rooms); i++) {
		const smlm_stream_t reads = reads_with(rooms[i]);
		const smlm_stream_t sends = sends_with(rooms[i]);

		for (uint32_t c = 0; c < SMLM_LINE_CASES; c++) {
			const uint32_t line = smlm_line_cases[c].run(&reads,
			    &sends);

			if (line != 0)
				smlm_unit_fail(unit, "stream_cases.c", (int)line,
				    smlm_line_cases[c].name);
			SMLM_CHECK_EQ(unit, uart.broken, 0);
		}
	}
}

/* ------------------------------------------- what the cases leave open */

static uint8_t
byte_at(uint32_t at)
{
	return ((uint8_t)(at * 167 + (at >> 8) * 13));
}

/* What an opening answers: the case, or 0 and what it lends. */
static uint32_t
open(const smlm_device_t *device, uint32_t operation, smlm_lent_t *lent)
{
	void *const state = device == &reader_device ? (void *)reader :
	    (void *)writer;

	*lent = (smlm_lent_t){ 0 };
	return ((uint32_t)device->scopes[operation].open(state, 0, 0, 0, lent));
}

static void
begin(uint32_t size)
{
	uart.interrupt = NULL;
	uart.starts = 0;
	half.size = size;
	renew_reader(NULL, SMLM_KINDS_END_Stream_reader_drop);
	renew_writer(NULL, DRAIN);
}

/* The number that a take carries which tells a loss, or 0 of any other answer. */
static uint32_t
told_loss(void)
{
	smlm_lent_t lent;
	const uint64_t answer = reader_device.scopes[TAKE].open(reader, 0, 0, 0,
	    &lent);

	return ((uint32_t)answer == LOST ? (uint32_t)(answer >> 32) : 0);
}

/* Each engine configures the halves at the speed that they are bound with. */
static void
test_speed(smlm_unit_t *unit)
{
	static const uint32_t speeds[] = { 57600,
	    SMLM_KINDS_GREATEST_Stream_reader_baud, 9600 };

	for (uint32_t i = 0; i < COUNT(speeds); i++) {
		speed[0] = speeds[i];
		begin(8);
		SMLM_CHECK_EQ(unit, uart.listens_at, speeds[i]);
		SMLM_CHECK_EQ(unit, uart.sends_at, speeds[i]);
	}
	speed[0] = SMLM_KINDS_DEFAULT_Stream_reader_baud;
}

/* What the UART itself lost is told in its place, and with what found no room. */
static void
test_uart_loses(smlm_unit_t *unit)
{
	static const uint8_t bytes[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
	smlm_lent_t lent;

	begin(8);
	smlm_serial_missed(reader, 1);
	SMLM_CHECK_EQ(unit, reader_ready.signaled, 1);
	smlm_serial_arrived(reader, bytes, 2);
	SMLM_CHECK_EQ(unit, told_loss(), 1);
	smlm_serial_missed(reader, 2);
	smlm_serial_arrived(reader, bytes + 2, 3);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, 2);
	/* A second loss: the three bytes between the two join it. */
	smlm_serial_missed(reader, 4);
	smlm_serial_arrived(reader, bytes + 5, 1);
	reader_device.scopes[TAKE].close(reader, 2);
	SMLM_CHECK_EQ(unit, told_loss(), 2 + 3 + 4);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), 0);
	SMLM_CHECK(unit, lent.length == 1 && lent.bytes[0] == bytes[5]);
	reader_device.scopes[TAKE].close(reader, 1);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), EMPTY);
}

/* What the UART received for a holder that has ended reaches no other. */
static void
test_uart_holds(smlm_unit_t *unit)
{
	static const uint8_t bytes[] = { 1, 2, 3 };
	smlm_lent_t lent;

	begin(8);
	uart.waiting = 2;
	reader_device.reset(reader, SMLM_KINDS_END_Stream_reader_drop);
	smlm_serial_arrived(reader, bytes, uart.waiting);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), EMPTY);
	smlm_serial_arrived(reader, bytes + 2, 1);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), 0);
	SMLM_CHECK(unit, lent.length == 1 && lent.bytes[0] == 3);
	reader_device.scopes[TAKE].close(reader, 1);
}

/* A count of lost bytes stays at the most that it can say. */
static void
test_loss_at_most(smlm_unit_t *unit)
{
	begin(8);
	smlm_serial_missed(reader, UINT32_MAX - 1);
	smlm_serial_missed(reader, 1);
	smlm_serial_missed(reader, 2);
	SMLM_CHECK_EQ(unit, told_loss(), UINT32_MAX);
	SMLM_CHECK_EQ(unit, told_loss(), 0);
}

/* The next number of a run, below below. */
static uint32_t seed;

static uint32_t
draw(uint32_t below)
{
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;
	return ((seed >> 8) % below);
}

/* The bytes that have come to the UART, whether it lost them or not. */
static uint32_t come;

/* Bytes arrive, one block or a few, or the UART loses some. */
static void
bytes_come(void)
{
	uint8_t bytes[4];
	const uint32_t count = draw(COUNT(bytes) + 1);

	if (count > 0 && draw(8) == 0) {
		come += count;
		smlm_serial_missed(reader, count);
		return;
	}
	for (uint32_t i = 0; i < count; i++)
		bytes[i] = byte_at(come++);
	smlm_serial_arrived(reader, bytes, count);
}

/*
 * One attempt of a program that has passed the bytes of the stream up to *at and
 * uses all that it is lent, or any number of them.
 */
static void
attempt(smlm_unit_t *unit, uint32_t *at, bool all)
{
	smlm_lent_t lent;
	const uint64_t answer = reader_device.scopes[TAKE].open(reader, 0, 0, 0,
	    &lent);
	uint32_t used;

	if ((uint32_t)answer == LOST)
		*at += (uint32_t)(answer >> 32);
	if (answer != 0)
		return;
	SMLM_CHECK(unit, lent.bytes == reader_place.room && lent.length > 0);
	interrupt_comes();
	for (uint32_t i = 0; i < lent.length; i++)
		SMLM_CHECK_EQ(unit, lent.bytes[i], byte_at(*at + i));
	used = draw(4) == 0 ? 0 : draw(lent.length + 1);
	if (all)
		used = lent.length;
	reader_device.scopes[TAKE].close(reader, used);
	*at += used;
}

/*
 * With an interrupt at each moment at which one can come, every byte is taken in
 * its place or counted once.
 */
static void
test_arrives_at_any_moment(smlm_unit_t *unit)
{
	uint32_t at, last;

	for (uint32_t run = 1; run <= 60; run++) {
		begin(rooms[run % COUNT(rooms)]);
		seed = run * 2654435761u | 1;
		come = at = 0;
		uart.interrupt = bytes_come;
		for (uint32_t turn = 0; turn < 3000; turn++) {
			attempt(unit, &at, false);
			SMLM_CHECK(unit, !smlm_unit_failed(unit));
		}
		uart.interrupt = NULL;
		do {
			last = at;
			attempt(unit, &at, true);
		} while (at != last);
		SMLM_CHECK_EQ(unit, at, come);
		SMLM_CHECK_EQ(unit, uart.broken, 0);
	}
}

/* The bytes that have left the UART, which are those that were accepted. */
static uint32_t out;
static uint32_t out_of_order;

static void
bytes_leave(void)
{
	uint8_t bytes[4];
	const uint32_t count = send(NULL, bytes, draw(COUNT(bytes) + 1));

	for (uint32_t i = 0; i < count; i++)
		out_of_order += bytes[i] != byte_at(out + i);
	out += count;
}

/* The same of a writer, whose callback writes a part of its room or nothing. */
static void
test_leaves_at_any_moment(smlm_unit_t *unit)
{
	smlm_lent_t lent;
	uint32_t at, count;

	for (uint32_t run = 1; run <= 60; run++) {
		begin(rooms[run % COUNT(rooms)]);
		seed = run * 2654435761u | 1;
		at = out = out_of_order = 0;
		uart.interrupt = bytes_leave;
		for (uint32_t turn = 0; turn < 3000; turn++) {
			if (open(&writer_device, SEND, &lent) != 0) {
				SMLM_CHECK(unit, at != out);
				interrupt_comes();
				continue;
			}
			SMLM_CHECK(unit, at != out || lent.length == writer->size);
			count = draw(lent.length + 1);
			for (uint32_t i = 0; i < count; i++)
				lent.room[i] = byte_at(at + i);
			interrupt_comes();
			if (draw(4) == 0) {
				writer_device.scopes[SEND].discard(writer);
				continue;
			}
			writer_device.scopes[SEND].close(writer, count);
			at += count;
		}
		uart.interrupt = NULL;
		while (uart.left > 0)
			bytes_leave();
		SMLM_CHECK_EQ(unit, out, at);
		SMLM_CHECK_EQ(unit, out_of_order, 0);
		SMLM_CHECK_EQ(unit, uart.broken, 0);
		SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
		SMLM_CHECK_EQ(unit, lent.length, writer->size);
	}
}

/*
 * The last transfer ends while a callback has the room behind it: its bytes keep
 * their place, and the room is whole behind it.
 */
static void
test_sent_while_lent(smlm_unit_t *unit)
{
	const smlm_scope_t *scope = &writer_device.scopes[SEND];
	uint8_t bytes[8];
	smlm_lent_t lent;

	begin(8);
	SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
	memcpy(lent.room, "abc", 3);
	scope->close(writer, 3);
	SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, 5);
	memcpy(lent.room, "de", 2);
	SMLM_CHECK_EQ(unit, send(NULL, bytes, 8), 3);
	SMLM_CHECK_EQ(unit, writer_ready.signaled, 1);
	scope->close(writer, 2);
	SMLM_CHECK_EQ(unit, send(NULL, bytes, 8), 2);
	SMLM_CHECK(unit, memcmp(bytes, "de", 2) == 0);

	SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
	scope->close(writer, 1);
	SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
	SMLM_CHECK_EQ(unit, send(NULL, bytes, 8), 1);
	scope->discard(writer);
	SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
	SMLM_CHECK_EQ(unit, lent.length, 8);
}

/* What the driver has moved within its rooms, since this was asked last. */
static uint32_t moved;

void *
smlm_counted_move(void *to, const void *from, size_t bytes)
{
	moved += (uint32_t)bytes;
	return (memmove(to, from, bytes));
}

static uint32_t
was_moved(void)
{
	const uint32_t bytes = moved;

	moved = 0;
	return (bytes);
}

/*
 * The copies: a take lends the room into which the bytes were copied as they
 * came, and moves just those that it leaves; a send's bytes go out from where its callback wrote them, and what is sent
 * while a transfer runs is one more, whose end alone is told.
 */
static void
test_copies(smlm_unit_t *unit)
{
	static const uint8_t bytes[] = { 1, 2, 3, 4, 5 };
	const smlm_scope_t *scope = &writer_device.scopes[SEND];
	uint8_t left[8];
	smlm_lent_t lent;

	begin(8);
	(void)was_moved();
	smlm_serial_arrived(reader, bytes, 3);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), 0);
	SMLM_CHECK(unit, lent.bytes == reader_place.room);
	reader_device.scopes[TAKE].close(reader, 3);
	SMLM_CHECK_EQ(unit, was_moved(), 0);
	/* Two that the callback leaves and two that came meanwhile, once each. */
	smlm_serial_arrived(reader, bytes, 3);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), 0);
	smlm_serial_arrived(reader, bytes + 3, 2);
	reader_device.scopes[TAKE].close(reader, 1);
	SMLM_CHECK_EQ(unit, was_moved(), 4);
	SMLM_CHECK(unit, memcmp(reader_place.room, bytes + 1, 4) == 0);
	SMLM_CHECK_EQ(unit, open(&reader_device, TAKE, &lent), 0);
	reader_device.scopes[TAKE].close(reader, 0);
	SMLM_CHECK_EQ(unit, was_moved(), 0);

	for (uint32_t i = 0; i < 4; i++) {
		SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), 0);
		SMLM_CHECK(unit, lent.room == writer_place.room + 2 * i);
		memset(lent.room, (int)i, 2);
		scope->close(writer, 2);
	}
	SMLM_CHECK_EQ(unit, open(&writer_device, SEND, &lent), BUSY);
	SMLM_CHECK(unit, uart.next == writer_place.room && uart.left == 2);
	SMLM_CHECK_EQ(unit, send(NULL, left, 2), 2);
	SMLM_CHECK_EQ(unit, writer_ready.signaled, 0);
	SMLM_CHECK(unit, uart.next == writer_place.room + 2 && uart.left == 6);
	SMLM_CHECK_EQ(unit, send(NULL, left, 6), 6);
	SMLM_CHECK_EQ(unit, writer_ready.signaled, 1);
	SMLM_CHECK_EQ(unit, uart.starts, 2);
	SMLM_CHECK_EQ(unit, was_moved(), 0);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_reader_cases),
	SMLM_UNIT_CASE(test_writer_cases),
	SMLM_UNIT_CASE(test_line_cases),
	SMLM_UNIT_CASE(test_speed),
	SMLM_UNIT_CASE(test_uart_loses),
	SMLM_UNIT_CASE(test_uart_holds),
	SMLM_UNIT_CASE(test_loss_at_most),
	SMLM_UNIT_CASE(test_arrives_at_any_moment),
	SMLM_UNIT_CASE(test_leaves_at_any_moment),
	SMLM_UNIT_CASE(test_sent_while_lent),
	SMLM_UNIT_CASE(test_copies),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
