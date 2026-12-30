/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial lines of the port (uart.c) and the alarm that its drivers share, over a
 * model of the hardware: the cases of every stream's driver and of a line's two
 * halves, on each UART; and what they leave open, the marks of a byte and of an overrun,
 * the divider, the end of a transfer, and the quiet of an engine that was given up.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "board.h"
#include "host_waits.h"
#include "stream_cases.h"
#include "timer.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	EMPTY = SMLM_KINDS_ERROR_Stream_reader_take_Empty,
	DRAIN = SMLM_KINDS_END_Stream_writer_drain,
	DROP = SMLM_KINDS_END_Stream_writer_drop,
	DROP_INPUT = SMLM_KINDS_END_Stream_reader_drop,
	DEFAULT_BAUD = SMLM_KINDS_DEFAULT_Stream_reader_baud
};

/* A pad for each half of each UART, by the UART's number. */
#define	WRITERS(ROW)	ROW(GP12, "GP12", 12) ROW(GP4, "GP4", 4)
#define	READERS(ROW)	ROW(GP1, "GP1", 1) ROW(GP9, "GP9", 9)
enum { WRITERS(SMLM_RP2_SERIAL_NUMBER) READERS(SMLM_RP2_SERIAL_NUMBER) };
static const smlm_unit_t units[] = {
	WRITERS(SMLM_RP2_WRITER_UNIT) READERS(SMLM_RP2_READER_UNIT) };
static const smlm_device_t writers[] = { WRITERS(SMLM_RP2_WRITER_ENTRY) };
static const smlm_device_t readers[] = { READERS(SMLM_RP2_READER_ENTRY) };

/* The storage of each half's place, and what was configured since the last end. */
typedef struct {
	uint32_t	uart;
	int64_t		speed[1];
	bool		reads, sends;
	struct {
		smlm_serial_reader_t	half;
		uint8_t			room[SMLM_RP2_SERIAL_ROOM];
	} reader;
	struct {
		smlm_serial_writer_t	half;
		uint8_t			room[SMLM_RP2_SERIAL_ROOM];
	} writer;
} line_t;
static line_t lines[SMLM_CHIP_UARTS] = {
	{ .uart = 0, .speed = { DEFAULT_BAUD } },
	{ .uart = 1, .speed = { DEFAULT_BAUD } } };

/* The other user of the alarm, whose time a test sets. */
static uint32_t bus_calls;

static void
bus_called(smlm_rp2_user_t *user, smlm_rp2_why_t why)
{
	(void)user;
	bus_calls += why == SMLM_RP2_TIME_HAS_COME;
}
static smlm_rp2_user_t bus = { .call = bus_called };

static smlm_host_waits_t host = { .quiet = uart_model_quiet };

void
smlm_rp2_doorbell_ring(void)
{
	(void)smlm_host_reads(&host);
}

/* Up to most bytes leave the UART, and the driver learns of a transfer's end. */
static uint32_t
send(void *hardware, uint8_t *bytes, uint32_t most)
{
	const line_t *const l = hardware;
	uint32_t count = 0;

	while (count < most && uart_model_leave(l->uart, &bytes[count]))
		count++;
	while (uart_model_state(l->uart).queued == 0 && uart_model_pass())
		;
	return (count);
}

/* The engine that has the line is given up, and what it sends still leaves. */
static void
give_up(line_t *l)
{
	uint8_t byte;

	smlm_rp2_shared_end();
	while (send(l, &byte, 1) > 0)
		;
	l->reads = l->sends = false;
}

static void
renew_reader(void *hardware, uint32_t end)
{
	line_t *const l = hardware;
	const smlm_device_t *const d = &readers[l->uart];

	if (l->reads)
		give_up(l);
	l->reads = true;
	memset(&l->reader, 0, sizeof(l->reader));
	d->ready->signaled = 0;
	d->configure(d->state, d->ready, &l->reader, l->speed, NULL, end);
}

static void
renew_writer(void *hardware, uint32_t end)
{
	line_t *const l = hardware;
	const smlm_device_t *const d = &writers[l->uart];

	if (l->sends)
		give_up(l);
	l->sends = true;
	memset(&l->writer, 0, sizeof(l->writer));
	d->ready->signaled = 0;
	d->configure(d->state, d->ready, &l->writer, l->speed, NULL, end);
}

/* Both halves of the line, for a new engine. */
static void
begin(line_t *l, uint32_t end)
{
	give_up(l);
	renew_reader(l, DROP_INPUT);
	renew_writer(l, end);
}

static void
reach(void *hardware, uint8_t byte)
{
	const line_t *const l = hardware;

	uart_model_arrive(l->uart, byte, 0);
}

static void
hand_over(void *hardware)
{
	const line_t *const l = hardware;

	uart_model_fall_silent(l->uart);
}

static void
arrive(void *hardware, const uint8_t *bytes, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		reach(hardware, bytes[i]);
	hand_over(hardware);
}

static void
settle(void *hardware)
{
	(void)hardware;
}

static smlm_stream_t
reads(line_t *l)
{
	return ((smlm_stream_t){ .device = &readers[l->uart], .state = &l->reader,
	    .hardware = l, .room = SMLM_RP2_SERIAL_ROOM, .renew = renew_reader,
	    .settle = hand_over, .arrive = arrive, .reach = reach });
}

static smlm_stream_t
sends(line_t *l)
{
	return ((smlm_stream_t){ .device = &writers[l->uart], .state = &l->writer,
	    .hardware = l, .room = SMLM_RP2_SERIAL_ROOM, .renew = renew_writer,
	    .settle = settle, .send = send });
}

/* ------------------------------------------- the cases of every stream */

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
		}
}

static void
test_stream_cases(smlm_unit_t *unit)
{
	for (uint32_t uart = 0; uart < SMLM_CHIP_UARTS; uart++) {
		const smlm_stream_t reader = reads(&lines[uart]);
		const smlm_stream_t writer = sends(&lines[uart]);

		uart_model_reset();
		run_cases(unit, &reader, smlm_reader_cases, SMLM_READER_CASES);
		run_cases(unit, &writer, smlm_writer_cases, SMLM_WRITER_CASES);
		give_up(&lines[uart]);
		for (uint32_t c = 0; c < SMLM_LINE_CASES; c++) {
			const uint32_t line = smlm_line_cases[c].run(&reader,
			    &writer);

			if (line != 0)
				smlm_unit_fail(unit, "stream_cases.c", (int)line,
				    smlm_line_cases[c].name);
		}
		give_up(&lines[uart]);
	}
}

/* ------------------------------------------------------------- the table */

/* A half's unit has its pad and its half, and the UART of both is one whole. */
static void
test_units(smlm_unit_t *unit)
{
	for (uint32_t uart = 0; uart < SMLM_CHIP_UARTS; uart++) {
		const smlm_unit_t *const from = &units[writers[uart].unit];
		const smlm_unit_t *const to = &units[readers[uart].unit];

		SMLM_CHECK_EQ(unit, from->pin_count, 2);
		SMLM_CHECK_EQ(unit, to->pin_count, 2);
		SMLM_CHECK_EQ(unit, from->pins[0], uart == 0 ? 12 : 4);
		SMLM_CHECK_EQ(unit, to->pins[0], uart == 0 ? 1 : 9);
		SMLM_CHECK_EQ(unit, from->pins[1], SMLM_RP2_FIRST_HALF + 2 * uart);
		SMLM_CHECK_EQ(unit, to->pins[1], SMLM_RP2_FIRST_HALF + 2 * uart + 1);
		SMLM_CHECK_EQ(unit, from->whole, 1 + uart);
		SMLM_CHECK_EQ(unit, to->whole, 1 + uart);
		uart_model_reset();
		renew_reader(&lines[uart], DROP_INPUT);
		SMLM_CHECK_EQ(unit, uart_model_pads(), 1u << to->pins[0]);
		renew_writer(&lines[uart], DRAIN);
		SMLM_CHECK_EQ(unit, uart_model_pads(),
		    1u << to->pins[0] | 1u << from->pins[0]);
		SMLM_CHECK_EQ(unit, uart_model_state(uart).begun, 1);
		SMLM_CHECK_EQ(unit, uart_model_state(1 - uart).begun, 0);
		give_up(&lines[uart]);
	}
}

/* ------------------------------------------------------------- the speed */

/*
 * Each engine has its own speed, whose divider is off by half a 64th at most, so the
 * line by less than 0.4 % of any speed.
 */
static void
test_speed(smlm_unit_t *unit)
{
	static const uint32_t speeds[] = { 300, 9600, 38400, 57600, 115200, 921600,
	    3000000, 3999999, SMLM_KINDS_GREATEST_Stream_reader_baud };
	line_t *const l = &lines[1];

	uart_model_reset();
	for (uint32_t i = 0; i < COUNT(speeds); i++) {
		const int64_t clock = (int64_t)4 * UART_BLOCK_CLOCK_HZ;
		int64_t made, off;

		l->speed[0] = speeds[i];
		begin(l, DRAIN);
		SMLM_CHECK_EQ(unit, uart_model_state(1).begun, i + 1);
		made = (int64_t)uart_model_state(1).divider * speeds[i];
		off = made > clock ? made - clock : clock - made;
		SMLM_CHECK(unit, off * 2 <= speeds[i]);
		SMLM_CHECK(unit, off * 250 < clock);
	}
	l->speed[0] = DEFAULT_BAUD;
	give_up(l);
}

/* A byte that came for the reader is there still once the writer is configured. */
static void
test_second_half(smlm_unit_t *unit)
{
	line_t *const l = &lines[0];

	uart_model_reset();
	renew_reader(l, DROP_INPUT);
	reach(l, 'a');
	renew_writer(l, DRAIN);
	SMLM_CHECK_EQ(unit, uart_model_state(0).waiting, 1);
	hand_over(l);
	SMLM_CHECK_EQ(unit, l->reader.half.have, 1);
	give_up(l);
}

/* ------------------------------------------------------------- the marks */

/* What a take answers: bytes, whose first and count it tells, or a loss. */
typedef struct {
	uint32_t	count;
	uint32_t	lost;
	uint8_t		first;
} taken_t;

static taken_t
take(line_t *l)
{
	const smlm_scope_t *const scope = &readers[l->uart].scopes[TAKE];
	smlm_lent_t lent = { 0 };
	const uint64_t answer = scope->open(&l->reader, 0, 0, 0, &lent);
	taken_t taken = { 0 };

	if (answer == 0) {
		taken.count = lent.length;
		taken.first = lent.bytes[0];
		scope->close(&l->reader, lent.length);
	} else if ((uint32_t)answer == LOST) {
		taken.lost = (uint32_t)(answer >> 32);
	}
	return (taken);
}

static void
check_taken(smlm_unit_t *unit, line_t *l, uint32_t count, uint8_t first,
    uint32_t lost)
{
	const taken_t taken = take(l);

	SMLM_CHECK_EQ(unit, taken.count, count);
	SMLM_CHECK_EQ(unit, taken.first, first);
	SMLM_CHECK_EQ(unit, taken.lost, lost);
}

static void
test_damaged(smlm_unit_t *unit)
{
	line_t *const l = &lines[0];

	uart_model_reset();
	begin(l, DRAIN);
	reach(l, 'a');
	reach(l, 'b');
	uart_model_arrive(0, 'x', UART_BLOCK_DAMAGED);
	reach(l, 'c');
	hand_over(l);
	check_taken(unit, l, 2, 'a', 0);
	check_taken(unit, l, 0, 0, 1);
	check_taken(unit, l, 1, 'c', 0);
	check_taken(unit, l, 0, 0, 0);
	give_up(l);
}

/* This many bytes come while the handler is kept out. */
static void
flood(line_t *l, uint8_t byte, uint32_t count)
{
	uart_model_mask(true);
	for (uint32_t i = 0; i < count; i++)
		reach(l, byte);
	uart_model_fall_silent(l->uart);
	uart_model_mask(false);
}

/*
 * An overrun is told behind the bytes that the queue held, though no byte follows, and
 * once: the mark of the next byte tells of the same.
 */
static void
test_overrun(smlm_unit_t *unit)
{
	line_t *const l = &lines[1];

	uart_model_reset();
	begin(l, DRAIN);
	flood(l, 'a', UART_BLOCK_DEPTH);
	check_taken(unit, l, UART_BLOCK_DEPTH, 'a', 0);
	check_taken(unit, l, 0, 0, 0);
	flood(l, 'b', UART_BLOCK_DEPTH + 3);
	check_taken(unit, l, UART_BLOCK_DEPTH, 'b', 0);
	check_taken(unit, l, 0, 0, 1);
	check_taken(unit, l, 0, 0, 0);
	arrive(l, (const uint8_t *)"cd", 2);
	check_taken(unit, l, 2, 'c', 0);
	check_taken(unit, l, 0, 0, 0);
	flood(l, 'e', UART_BLOCK_DEPTH + 1);
	check_taken(unit, l, UART_BLOCK_DEPTH, 'e', 0);
	check_taken(unit, l, 0, 0, 1);
	give_up(l);
}

/* A loss of the time of one holder is not told to the next, whether a mark is due. */
static void
test_overrun_forgotten(smlm_unit_t *unit)
{
	line_t *const l = &lines[0];

	uart_model_reset();
	begin(l, DRAIN);
	for (uint32_t extra = 0; extra < 2; extra++) {
		uart_model_mask(true);
		for (uint32_t i = 0; i < UART_BLOCK_DEPTH + extra; i++)
			reach(l, 'a');
		readers[0].reset(&l->reader, DROP_INPUT);
		uart_model_mask(false);
		arrive(l, (const uint8_t *)"b", 1);
		check_taken(unit, l, 1, 'b', 0);
		check_taken(unit, l, 0, 0, 0);
	}
	give_up(l);
}

/* ------------------------------------------------------------ a transfer */

/* A send of count bytes, each its number. */
static void
send_numbers(smlm_unit_t *unit, line_t *l, uint32_t count)
{
	const smlm_scope_t *const scope = &writers[l->uart].scopes[SEND];
	smlm_lent_t lent = { 0 };

	SMLM_CHECK(unit, scope->open(&l->writer, 0, 0, 0, &lent) == 0);
	SMLM_CHECK(unit, lent.length >= count);
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)i;
	scope->close(&l->writer, count);
}

/*
 * The bytes of a transfer leave in their order, and it is reported when the last is
 * off the wire and no sooner.  The queue is filled by an interrupt for each 28 bytes
 * behind the first 33, with one for the wire's own.
 */
static void
test_transfer(smlm_unit_t *unit)
{
	line_t *const l = &lines[0];
	const smlm_ready_t *const ready = writers[0].ready;

	uart_model_reset();
	begin(l, DRAIN);
	for (uint32_t count = 1; count <= SMLM_RP2_SERIAL_ROOM; count++) {
		const uint32_t before = uart_model_state(0).interrupts;
		uint32_t wrong = 0;
		uint8_t byte = 0;

		writers[0].ready->signaled = 0;
		send_numbers(unit, l, count);
		for (uint32_t i = 0; i < count; i++) {
			wrong += ready->signaled != 0;
			wrong += !uart_model_leave(0, &byte);
			wrong += byte != (uint8_t)i;
		}
		wrong += uart_model_leave(0, &byte);
		while (uart_model_pass())
			;
		SMLM_CHECK_EQ(unit, wrong, 0);
		SMLM_CHECK_EQ(unit, ready->signaled, 1);
		SMLM_CHECK(unit, uart_model_state(0).interrupts - before ==
		    (count <= 33 ? 0 : (count - 33 + 27) / 28));
	}
	give_up(l);
}

/* A holder that ends and drops leaves the queue's bytes and the wire's, and no more. */
static void
test_dropped(smlm_unit_t *unit)
{
	line_t *const l = &lines[0];
	uint8_t bytes[SMLM_RP2_SERIAL_ROOM];

	uart_model_reset();
	begin(l, DROP);
	send_numbers(unit, l, SMLM_RP2_SERIAL_ROOM);
	reach(l, 'a');
	writers[0].reset(&l->writer, DROP);
	hand_over(l);
	check_taken(unit, l, 1, 'a', 0);
	SMLM_CHECK_EQ(unit, send(l, bytes, sizeof(bytes)), UART_BLOCK_DEPTH + 1);
	SMLM_CHECK_EQ(unit, writers[0].ready->signaled, 1);
	give_up(l);
}

/* ------------------------------------------------------------- the quiet */

/*
 * An engine that is given up is sent for to the end out of its arena, and the port is
 * quiet no sooner; what arrives from the giving up on goes to nobody.
 */
static void
test_given_up(smlm_unit_t *unit)
{
	line_t *const l = &lines[1];
	line_t left;
	uint8_t bytes[100];

	uart_model_reset();
	smlm_rp2_shared_end();
	SMLM_CHECK(unit, uart_model_quiet());
	begin(l, DRAIN);
	SMLM_CHECK(unit, !uart_model_quiet());
	send_numbers(unit, l, sizeof(bytes));
	smlm_rp2_shared_end();
	SMLM_CHECK(unit, !smlm_host_reads(&host));
	arrive(l, (const uint8_t *)"abcdefghijkl", 12);
	SMLM_CHECK_EQ(unit, l->reader.half.have, 0);
	SMLM_CHECK_EQ(unit, send(l, bytes, 99), 99);
	SMLM_CHECK(unit, !uart_model_quiet());
	/* Off the wire, and not looked for yet. */
	SMLM_CHECK(unit, uart_model_leave(1, bytes));
	SMLM_CHECK_EQ(unit, bytes[0], 99);
	while (uart_model_pass())
		;
	SMLM_CHECK(unit, host.knows);

	/* The arenas are another's from here on. */
	memset(&l->reader, 0xa5, sizeof(l->reader));
	memset(&l->writer, 0xa5, sizeof(l->writer));
	left = *l;
	smlm_rp2_shared_end();
	arrive(l, (const uint8_t *)"abcdefghijkl", 12);
	SMLM_CHECK(unit, memcmp(&left, l, sizeof(left)) == 0);
	l->reads = l->sends = false;

	/* The next engine finds nothing of it. */
	renew_reader(l, DROP_INPUT);
	check_taken(unit, l, 0, 0, 0);
	arrive(l, (const uint8_t *)"m", 1);
	check_taken(unit, l, 1, 'm', 0);
	give_up(l);
	SMLM_CHECK(unit, uart_model_quiet());
}

/*
 * The next engine may have a line of the same UART on other pads.  Those of the one
 * before are free then, so the reader hears its own, and what is sent leaves by one.
 */
static void
test_other_pads(smlm_unit_t *unit)
{
	static const smlm_rp2_serial_pad_t receives = {
	    .half = { &smlm_rp2_uarts[0], SMLM_RP2_SERIAL_ROOM }, .pad = 13 };
	static const smlm_rp2_serial_pad_t transmits = {
	    .half = { &smlm_rp2_uarts[0], SMLM_RP2_SERIAL_ROOM }, .pad = 16 };
	line_t *const l = &lines[0];

	uart_model_reset();
	renew_reader(&lines[1], DROP_INPUT);
	begin(l, DRAIN);
	give_up(l);
	memset(&l->reader, 0, sizeof(l->reader));
	memset(&l->writer, 0, sizeof(l->writer));
	smlm_rp2_serial_writer_configure((void *)(uintptr_t)&transmits,
	    writers[0].ready, &l->writer, l->speed, NULL, DRAIN);
	smlm_rp2_serial_reader_configure((void *)(uintptr_t)&receives,
	    readers[0].ready, &l->reader, l->speed, NULL, DROP_INPUT);
	SMLM_CHECK_EQ(unit, uart_model_pads(), 1u << 16 | 1u << 13 | 1u << 9);
	arrive(l, (const uint8_t *)"a", 1);
	check_taken(unit, l, 1, 'a', 0);
	give_up(l);
	give_up(&lines[1]);
}

/*
 * A silent line is high at every step, from its first configuration on: as its
 * engine ends amid a transfer, as the next takes the same pads in either order,
 * and where the next has the UART on another pad.
 */
static void
test_level(smlm_unit_t *unit)
{
	static const smlm_rp2_serial_pad_t transmits = {
	    .half = { &smlm_rp2_uarts[0], SMLM_RP2_SERIAL_ROOM }, .pad = 16 };
	const uint32_t both = 1u << 12 | 1u << 1;
	line_t *const l = &lines[0];

	uart_model_reset();
	SMLM_CHECK_EQ(unit, uart_model_high(), 0);
	renew_reader(l, DROP_INPUT);
	SMLM_CHECK_EQ(unit, uart_model_high(), 1u << 1);
	renew_writer(l, DRAIN);
	SMLM_CHECK_EQ(unit, uart_model_high(), both);
	send_numbers(unit, l, 40);
	give_up(l);
	SMLM_CHECK_EQ(unit, uart_model_high(), both);

	begin(l, DRAIN);
	SMLM_CHECK_EQ(unit, uart_model_high(), both);
	SMLM_CHECK_EQ(unit, uart_model_fell(), 0);
	give_up(l);
	renew_writer(l, DRAIN);
	SMLM_CHECK_EQ(unit, uart_model_high(), both);
	renew_reader(l, DROP_INPUT);
	SMLM_CHECK_EQ(unit, uart_model_fell(), 0);
	give_up(l);

	memset(&l->writer, 0, sizeof(l->writer));
	smlm_rp2_serial_writer_configure((void *)(uintptr_t)&transmits,
	    writers[0].ready, &l->writer, l->speed, NULL, DRAIN);
	SMLM_CHECK_EQ(unit, uart_model_pads(), 1u << 16);
	SMLM_CHECK_EQ(unit, uart_model_high(), 1u << 16 | both);
	SMLM_CHECK_EQ(unit, uart_model_fell(), 0);
	give_up(l);
}

/* ------------------------------------------------------- the drivers' alarm */

static void
bus_at(uint64_t at)
{
	const uint32_t before = save_and_disable_interrupts();

	smlm_rp2_shared_join(&bus);
	smlm_rp2_shared_alarm(&bus, at);
	restore_interrupts(before);
}

/* Each user is called once in its time, whichever asked last. */
static void
test_shared_alarm(smlm_unit_t *unit)
{
	line_t *const l = &lines[0];
	uint8_t byte;

	uart_model_reset();
	bus_calls = 0;
	begin(l, DRAIN);
	bus_at(1000000);
	send_numbers(unit, l, 1);
	bus_at(2000000);
	SMLM_CHECK(unit, uart_model_leave(0, &byte));
	SMLM_CHECK(unit, uart_model_pass());
	SMLM_CHECK(unit, smlm_rp2_now_us() < 1000000);
	SMLM_CHECK_EQ(unit, writers[0].ready->signaled, 1);
	SMLM_CHECK_EQ(unit, bus_calls, 0);
	SMLM_CHECK(unit, uart_model_pass());
	SMLM_CHECK(unit, smlm_rp2_now_us() == 2000000);
	SMLM_CHECK_EQ(unit, bus_calls, 1);
	SMLM_CHECK(unit, !uart_model_pass());
	bus_at(3000000);
	bus_at(SMLM_NEVER);
	SMLM_CHECK(unit, !uart_model_pass());
	give_up(l);
	SMLM_CHECK(unit, uart_model_quiet());
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_stream_cases),
	SMLM_UNIT_CASE(test_units),
	SMLM_UNIT_CASE(test_speed),
	SMLM_UNIT_CASE(test_second_half),
	SMLM_UNIT_CASE(test_damaged),
	SMLM_UNIT_CASE(test_overrun),
	SMLM_UNIT_CASE(test_overrun_forgotten),
	SMLM_UNIT_CASE(test_transfer),
	SMLM_UNIT_CASE(test_dropped),
	SMLM_UNIT_CASE(test_given_up),
	SMLM_UNIT_CASE(test_other_pads),
	SMLM_UNIT_CASE(test_level),
	SMLM_UNIT_CASE(test_shared_alarm),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
