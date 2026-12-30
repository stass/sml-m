/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The serial line of a board under Zephyr, from its entries' state to Nordic's controller
 * (serial_line.c, glue/boards/nrf_uarte.c), over a model of the latter: the cases of every
 * stream's driver and of a line's two halves; and what they leave open, the ring that the
 * controller writes by itself, a damaged byte, a handler that comes late, the pads, the
 * speeds, and the quiet of an engine that was given up.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "fake_kernel.h"
#include "host_waits.h"
#include "serial_pads.h"
#include "smlm_zephyr_port.h"
#include "stream_cases.h"
#include "uarte_model.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	TAKE = SMLM_KINDS_OPERATION_Stream_reader_take,
	SEND = SMLM_KINDS_OPERATION_Stream_writer_send,
	LOST = SMLM_KINDS_ERROR_Stream_reader_take_Lost,
	DRAIN = SMLM_KINDS_END_Stream_writer_drain,
	DROP = SMLM_KINDS_END_Stream_writer_drop,
	DROP_INPUT = SMLM_KINDS_END_Stream_reader_drop,
	RING = SMLM_ZEPHYR_LINE_RING,
	ROOM = SMLM_ZEPHYR_SERIAL_ROOM,
	SILENCE = 4,		/* bytes' time in which a silence is told */
	NONE = SMLM_ZEPHYR_PADS,
	LEFT = 0xa5
};

/* Two contacts, each with both halves, in the order of the entries. */
#define	CONTACTS(ROW)	ROW(P1, "P1", 3) ROW(P2, "P2", 4)
enum { CONTACTS(SMLM_ZEPHYR_SERIAL_NUMBER) };
static const smlm_unit_t units[] = { CONTACTS(SMLM_ZEPHYR_SERIAL_UNIT) };
static const smlm_device_t devices[] = { CONTACTS(SMLM_ZEPHYR_SERIAL_ENTRY) };
enum { READER = 0, WRITER = 3, OTHER_READER = 2, OTHER_WRITER = 1 };

/* The storage of each half's place, as the entries state it, and what is configured. */
static struct {
	int64_t		speed[1];
	bool		reads, sends;
	struct {
		smlm_serial_reader_t	half;
		uint8_t			room[ROOM];
		uint8_t			ring[RING];
	} reader;
	struct {
		smlm_serial_writer_t	half;
		uint8_t			room[ROOM];
	} writer;
} line = { .speed = { SMLM_KINDS_DEFAULT_Stream_reader_baud } };

static smlm_host_waits_t host = { .quiet = smlm_zephyr_line_quiet };

void
smlm_zephyr_doorbell_ring(void)
{
	(void)smlm_host_reads(&host);
}

static uint32_t
send(void *hardware, uint8_t *bytes, uint32_t most)
{
	uint32_t count = 0;

	(void)hardware;
	while (count < most && uarte_model_leave(&bytes[count]))
		count++;
	return (count);
}

/* The engine that has the line is given up, and what it sends still leaves. */
static void
give_up(void)
{
	uint8_t byte;

	smlm_zephyr_serial_quiesce();
	(void)smlm_host_reads(&host);
	while (uarte_model_leave(&byte))
		;
	uarte_model_pass(2 * SILENCE);
	smlm_host_has_to_know(&host);
	line.reads = line.sends = false;
}

static void
configure(uint32_t entry, uint32_t end)
{
	const smlm_device_t *const d = &devices[entry];
	const bool reads = entry % 2 == READER;

	d->ready->signaled = 0;
	if (reads)
		memset(&line.reader, 0, sizeof(line.reader));
	else
		memset(&line.writer, 0, sizeof(line.writer));
	d->configure(d->state, d->ready, reads ? (void *)&line.reader : &line.writer,
	    line.speed, NULL, end);
}

static void
renew_reader(void *hardware, uint32_t end)
{
	(void)hardware;
	if (line.reads)
		give_up();
	configure(READER, end);
	line.reads = true;
}

static void
renew_writer(void *hardware, uint32_t end)
{
	(void)hardware;
	if (line.sends)
		give_up();
	configure(WRITER, end);
	line.sends = true;
}

/* Both halves of the line, for a new engine. */
static void
begin(uint32_t end)
{
	give_up();
	renew_reader(NULL, DROP_INPUT);
	renew_writer(NULL, end);
}

static void
reach(void *hardware, uint8_t byte)
{
	(void)hardware;
	uarte_model_arrive(byte);
}

static void
fall_silent(void *hardware)
{
	(void)hardware;
	uarte_model_pass(SILENCE);
}

static void
arrive(void *hardware, const uint8_t *bytes, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		reach(hardware, bytes[i]);
	fall_silent(hardware);
}

static void
settle(void *hardware)
{
	(void)hardware;
}

static void
lose(void *hardware)
{
	(void)hardware;
	uarte_model_damage();
	uarte_model_pass(3 * SILENCE);
}

static const smlm_stream_t reader = { .device = &devices[READER],
    .state = &line.reader, .room = ROOM, .renew = renew_reader,
    .settle = fall_silent, .arrive = arrive, .lose = lose, .reach = reach };
static const smlm_stream_t writer = { .device = &devices[WRITER],
    .state = &line.writer, .room = ROOM, .renew = renew_writer, .settle = settle,
    .send = send };

/* ------------------------------------------- the cases of every stream */

static void
run_cases(smlm_unit_t *unit, const smlm_stream_t *stream,
    const smlm_stream_case_t *cases, uint32_t count)
{
	for (uint32_t c = 0; c < count; c++)
		for (uint32_t seed = 1; seed <= 20; seed++) {
			const uint32_t at = cases[c].run(stream, seed);

			if (at != 0)
				smlm_unit_fail(unit, "stream_cases.c", (int)at,
				    cases[c].name);
		}
}

static void
test_stream_cases(smlm_unit_t *unit)
{
	uarte_model_reset(false);
	run_cases(unit, &reader, smlm_reader_cases, SMLM_READER_CASES);
	run_cases(unit, &writer, smlm_writer_cases, SMLM_WRITER_CASES);
	give_up();
	for (uint32_t c = 0; c < SMLM_LINE_CASES; c++) {
		const uint32_t at = smlm_line_cases[c].run(&reader, &writer);

		if (at != 0)
			smlm_unit_fail(unit, "stream_cases.c", (int)at,
			    smlm_line_cases[c].name);
	}
	give_up();
}

/* ------------------------------------------------------------- the table */

/*
 * A half's unit has its pad and its half, and the controller is the whole of both.  A
 * reader's place has room for the ring, and each of the chip's speeds is admitted by
 * itself.
 */
static void
test_entries(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(devices); i++) {
		const smlm_unit_t *const own = &units[devices[i].unit];

		SMLM_CHECK_EQ(unit, own->pin_count, 2);
		SMLM_CHECK_EQ(unit, own->pins[0], 3 + i / 2);
		SMLM_CHECK_EQ(unit, own->pins[1], SMLM_ZEPHYR_FIRST_HALF + i % 2);
		SMLM_CHECK_EQ(unit, own->whole, 1);
		SMLM_CHECK_EQ(unit, devices[i].range_counts[0], 18);
		SMLM_CHECK(unit, devices[i].ready == devices[i % 2].ready);
	}
	SMLM_CHECK_EQ(unit, devices[READER].storage.fixed, sizeof(line.reader));
	SMLM_CHECK_EQ(unit, devices[WRITER].storage.fixed, sizeof(line.writer));
}

/* ------------------------------------------------------------- the pads */

/*
 * Each half has its pad from its configuration on, in either order; the controller goes
 * on with what it was at; and an end leaves both pads to nobody, at the wire's own level.
 */
static void
test_pads(smlm_unit_t *unit)
{
	static const uint32_t orders[][2] = { { READER, WRITER }, { WRITER, READER },
		{ OTHER_READER, OTHER_WRITER }, { OTHER_WRITER, OTHER_READER } };

	uarte_model_reset(false);
	for (uint32_t i = 0; i < COUNT(orders); i++) {
		const uint32_t in = i < 2 ? 3 : 4, out = 7 - in;

		SMLM_CHECK(unit, !uarte_model_on());
		configure(orders[i][0], DROP);
		configure(orders[i][1], DROP);
		SMLM_CHECK(unit, uarte_model_on() && uarte_model_receives());
		SMLM_CHECK_EQ(unit, uarte_model_pad(true), in);
		SMLM_CHECK_EQ(unit, uarte_model_pad(false), out);
		SMLM_CHECK(unit, !uarte_model_drives(in) && uarte_model_pulled_up(in));
		SMLM_CHECK(unit, uarte_model_drives(out));
		arrive(NULL, (const uint8_t *)"a", 1);
		SMLM_CHECK_EQ(unit, line.reader.half.have, 1);
		give_up();
		SMLM_CHECK(unit, smlm_zephyr_line_quiet() && !uarte_model_on());
		SMLM_CHECK_EQ(unit, uarte_model_pad(true), NONE);
		SMLM_CHECK_EQ(unit, uarte_model_pad(false), NONE);
		SMLM_CHECK(unit, !uarte_model_drives(out) && uarte_model_pulled_up(out));
	}
	/* A half by itself. */
	configure(WRITER, DRAIN);
	SMLM_CHECK(unit, uarte_model_on() && !uarte_model_receives());
	SMLM_CHECK_EQ(unit, uarte_model_pad(true), NONE);
	give_up();
	SMLM_CHECK(unit, smlm_zephyr_line_quiet());
}

static void
test_speeds(smlm_unit_t *unit)
{
	uarte_model_reset(false);
	for (uint32_t i = 0; i < devices[READER].range_counts[0]; i++) {
		const smlm_range_t *const speed = &devices[READER].admits[i];

		SMLM_CHECK(unit, speed->least == speed->greatest);
		line.speed[0] = speed->least;
		begin(DRAIN);
		SMLM_CHECK_EQ(unit, uarte_model_baud(), speed->least);
		arrive(NULL, (const uint8_t *)"ab", 2);
		SMLM_CHECK_EQ(unit, line.reader.half.have, 2);
	}
	line.speed[0] = SMLM_KINDS_DEFAULT_Stream_reader_baud;
	give_up();
}

/* ------------------------------------------------------------- the ring */

/* What a take answers: bytes, whose first and count it tells, or a loss. */
typedef struct {
	uint32_t	count;
	uint32_t	lost;
	uint8_t		first;
	bool		in_order;	/* each one more than the byte before it */
} taken_t;

static taken_t
take(void)
{
	const smlm_scope_t *const scope = &devices[READER].scopes[TAKE];
	smlm_lent_t lent = { 0 };
	const uint64_t answer = scope->open(&line.reader, 0, 0, 0, &lent);
	taken_t taken = { .in_order = true };

	if (answer == 0) {
		taken.count = lent.length;
		taken.first = lent.bytes[0];
		for (uint32_t i = 1; i < lent.length; i++)
			taken.in_order &= lent.bytes[i] ==
			    (uint8_t)(lent.bytes[i - 1] + 1);
		scope->close(&line.reader, lent.length);
	} else if ((uint32_t)answer == LOST) {
		taken.lost = (uint32_t)(answer >> 32);
	}
	return (taken);
}

static void
check_taken(smlm_unit_t *unit, uint32_t count, uint8_t first, uint32_t lost)
{
	const taken_t taken = take();

	SMLM_CHECK_EQ(unit, taken.count, count);
	SMLM_CHECK_EQ(unit, taken.first, first);
	SMLM_CHECK_EQ(unit, taken.lost, lost);
	SMLM_CHECK(unit, taken.in_order);
}

/* count bytes come without a pause, each one more than the byte before it. */
static void
flow(uint8_t from, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		uarte_model_arrive((uint8_t)(from + i));
}

/*
 * A line that never falls silent is handed over all the same, by an interrupt for each
 * 32 bytes, and what stands behind the last of these once it is silent, by one more.
 */
static void
test_flow(smlm_unit_t *unit)
{
	uint32_t before;

	uarte_model_reset(false);
	begin(DRAIN);
	fall_silent(NULL);
	before = uarte_model_interrupts();
	for (uint32_t came_by = 1; came_by <= 200; came_by++) {
		flow((uint8_t)(came_by - 1), 1);
		SMLM_CHECK(unit, line.reader.half.have + RING / 4 >= came_by);
	}
	SMLM_CHECK_EQ(unit, uarte_model_interrupts() - before, 200 / (RING / 4));
	fall_silent(NULL);
	SMLM_CHECK_EQ(unit, uarte_model_interrupts() - before, 200 / (RING / 4) + 1);
	check_taken(unit, 200, 0, 0);
	check_taken(unit, 0, 0, 0);
	give_up();
}

enum { STEP = RING / 4, MORE = STEP + 7 };
static uint32_t came;

static void
come_more(void)
{
	flow(STEP, MORE);
	came = MORE;
}

/*
 * What comes while the handler works is told of, though the count that it asks to be
 * called at was passed by then.
 */
static void
test_flow_meanwhile(smlm_unit_t *unit)
{
	uint32_t turn = 0;

	uarte_model_reset(false);
	do {
		turn++;
		came = 0;
		begin(DRAIN);
		flow(0, STEP - 1);
		uarte_model_amid(come_more, turn);
		flow(STEP - 1, 1);
		uarte_model_amid(NULL, 0);
		flow((uint8_t)(STEP + came), 100);
		fall_silent(NULL);
		check_taken(unit, STEP + came + 100, 0, 0);
	} while (came > 0);
	SMLM_CHECK(unit, turn > 6);
	give_up();
}

/* A byte that comes just as a silence is told is not lent before it is written. */
static void
test_byte_at_silence(smlm_unit_t *unit)
{
	uarte_model_reset(false);
	begin(DRAIN);
	flow(1, RING);
	fall_silent(NULL);
	check_taken(unit, RING, 1, 0);
	uarte_model_arrive_as_silent(200);
	check_taken(unit, 0, 0, 0);
	fall_silent(NULL);
	check_taken(unit, 1, 200, 0);
	give_up();
}

/* The word of a stop that nobody asked for changes nothing, wherever the ring is. */
static void
test_unasked_stop(smlm_unit_t *unit)
{
	uarte_model_reset(false);
	for (uint32_t place = 0; place <= RING; place++) {
		begin(DRAIN);
		flow(0, place);
		uarte_model_say_stopped();
		flow((uint8_t)place, 40);
		fall_silent(NULL);
		check_taken(unit, place + 40, 0, 0);
		uarte_model_say_stopped();
		give_up();
		SMLM_CHECK(unit, smlm_zephyr_line_quiet());
	}
}

/*
 * The handler is kept out while bytes come.  Up to where the ring could be written over
 * none is lost, and behind that all of them, by their number.
 */
static void
test_late(smlm_unit_t *unit)
{
	uarte_model_reset(false);
	begin(DRAIN);
	for (uint32_t count = 1; count < 5 * RING; count++) {
		const bool safe = count <= RING - 16;

		flow(0, 3);
		fall_silent(NULL);
		check_taken(unit, 3, 0, 0);
		uarte_model_mask(true);
		flow(7, count);
		uarte_model_pass(SILENCE);
		uarte_model_mask(false);
		uarte_model_pass(2 * SILENCE);
		check_taken(unit, safe ? count : 0, safe ? 7 : 0, safe ? 0 : count);
		check_taken(unit, 0, 0, 0);
	}
	give_up();
}

/*
 * A damaged byte is never lent, nor what the ring had in its place.  It is lost with
 * those that were not handed over yet, and the line goes on, whether the chip counts it
 * or not.  Where it does not, only a loss of nothing else is known to be one more.
 */
static void
test_damaged(smlm_unit_t *unit)
{
	for (uint32_t counts = 0; counts < 2; counts++) {
		uarte_model_reset(counts != 0);
		begin(DRAIN);
		for (uint32_t place = 0; place < 2 * RING; place++) {
			flow((uint8_t)place, 1);
			fall_silent(NULL);
			check_taken(unit, 1, (uint8_t)place, 0);
			/* By itself, and behind two that nobody was told of. */
			uarte_model_damage();
			uarte_model_pass(3 * SILENCE);
			check_taken(unit, 0, 0, 1);
			flow(1, 2);
			uarte_model_damage();
			flow(9, 1);
			uarte_model_pass(3 * SILENCE);
			check_taken(unit, 0, 0, 3 + counts);
			flow(17, 5);
			fall_silent(NULL);
			check_taken(unit, 5, 17, 0);
		}
		give_up();
	}
}

static uint32_t behind_damage;

static void
come_damaged(void)
{
	uarte_model_damage();
	flow(200, behind_damage);
}

/* A byte that comes damaged behind the handler's look at the errors is no less so. */
static void
test_damaged_meanwhile(smlm_unit_t *unit)
{
	for (uint32_t run = 0; run < 100; run++) {
		const uint32_t counts = run % 2;

		behind_damage = 1 + run / 2;
		uarte_model_reset(counts != 0);
		begin(DRAIN);
		flow(1, RING);
		fall_silent(NULL);
		check_taken(unit, RING, 1, 0);
		flow(1, 5);
		uarte_model_amid(come_damaged, 1);
		uarte_model_pass(4 * SILENCE);
		check_taken(unit, 0, 0, 5 + counts + behind_damage);
		give_up();
	}
}

/* What the receiver held as it stopped is not the first of what comes afterwards. */
static void
test_held(smlm_unit_t *unit)
{
	uarte_model_reset(true);
	begin(DRAIN);
	uarte_model_damage();
	flow(50, 4);
	uarte_model_pass(3 * SILENCE);
	check_taken(unit, 0, 0, 5);
	flow(1, 40);
	fall_silent(NULL);
	check_taken(unit, 40, 1, 0);
	give_up();
}

/*
 * What is behind the reader's end is the next holder's, and a loss of the one before is
 * not told to it.  Neither is what the receiver holds as it stops, nor an error that the
 * handler sees only behind the end: the next holder's bytes begin where the receiver
 * begins anew, and a loss of its own is told.
 */
static void
test_dropped_input(smlm_unit_t *unit)
{
	uarte_model_reset(true);
	begin(DRAIN);
	flow(1, 9);
	devices[READER].reset(&line.reader, DROP_INPUT);
	flow(100, 3);
	fall_silent(NULL);
	check_taken(unit, 3, 100, 0);
	flow(1, 9);
	uarte_model_damage();
	devices[READER].reset(&line.reader, DROP_INPUT);
	uarte_model_pass(3 * SILENCE);
	check_taken(unit, 0, 0, 0);
	uarte_model_damage();
	flow(1, 4);
	devices[READER].reset(&line.reader, DROP_INPUT);
	uarte_model_pass(3 * SILENCE);
	check_taken(unit, 0, 0, 0);
	flow(100, 3);
	fall_silent(NULL);
	check_taken(unit, 3, 100, 0);

	flow(1, 9);
	uarte_model_mask(true);
	uarte_model_damage();
	devices[READER].reset(&line.reader, DROP_INPUT);
	uarte_model_mask(false);
	uarte_model_pass(3 * SILENCE);
	check_taken(unit, 0, 0, 0);
	flow(100, 3);
	fall_silent(NULL);
	check_taken(unit, 3, 100, 0);
	uarte_model_damage();
	uarte_model_pass(3 * SILENCE);
	check_taken(unit, 0, 0, 1);
	give_up();
}

/* The next of a run's numbers, below bound. */
static uint32_t
draw(uint32_t *state, uint32_t bound)
{
	*state = *state * 1664525u + 1013904223u;
	return ((*state >> 16) % bound);
}

/*
 * Bytes by their numbers, with pauses, a handler that is late, and errors: what is taken
 * and what is told as lost is all that came, in its place.  The handler is late only
 * while the receiver runs: one that stands still counts nothing.
 */
static void
test_random(smlm_unit_t *unit)
{
	for (uint32_t seed = 1; seed <= 300; seed++) {
		uint32_t state = seed;
		uint32_t next = 0, known = 0, wrong = 0;

		uarte_model_reset(true);
		begin(DRAIN);
		for (uint32_t step = 0; step < 60; step++) {
			const uint32_t drawn = draw(&state, 16);
			const uint32_t what = drawn == 0 && !uarte_model_receives() ?
			    1 : drawn;
			const uint32_t count = draw(&state, 60);
			taken_t taken;

			if (what == 0)
				uarte_model_mask(true);
			flow((uint8_t)next, count);
			next += count;
			if (what == 0) {
				flow((uint8_t)next, 2 * count);
				next += 2 * count;
				uarte_model_mask(false);
			}
			if (what == 1) {
				uarte_model_damage();
				next++;
			}
			if (what < 8)
				uarte_model_pass(1 + what);
			for (taken = take(); taken.count + taken.lost > 0; taken = take()) {
				wrong += !taken.in_order;
				wrong += taken.count > 0 && taken.first != (uint8_t)known;
				known += taken.count + taken.lost;
			}
		}
		uarte_model_pass(3 * SILENCE);
		for (taken_t taken = take(); taken.count + taken.lost > 0; taken = take())
			known += taken.count + taken.lost;
		SMLM_CHECK_EQ(unit, wrong, 0);
		SMLM_CHECK_EQ(unit, known, next);
		give_up();
	}
}

/* ------------------------------------------------------------ a transfer */

/* A send of count bytes, each its number. */
static void
send_numbers(smlm_unit_t *unit, uint32_t count)
{
	const smlm_scope_t *const scope = &devices[WRITER].scopes[SEND];
	smlm_lent_t lent = { 0 };

	SMLM_CHECK(unit, scope->open(&line.writer, 0, 0, 0, &lent) == 0);
	SMLM_CHECK(unit, lent.length >= count);
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)i;
	scope->close(&line.writer, count);
}

/* A transfer is told of once, when its last byte has left, and by one interrupt. */
static void
test_transfer(smlm_unit_t *unit)
{
	const smlm_ready_t *const ready = devices[WRITER].ready;

	uarte_model_reset(false);
	begin(DRAIN);
	for (uint32_t count = 1; count <= ROOM; count++) {
		const uint32_t before = uarte_model_interrupts();
		uint32_t wrong = 0;
		uint8_t byte = 0;

		devices[WRITER].ready->signaled = 0;
		send_numbers(unit, count);
		for (uint32_t i = 0; i < count; i++) {
			wrong += ready->signaled != 0;
			wrong += !uarte_model_leave(&byte);
			wrong += byte != (uint8_t)i;
		}
		wrong += uarte_model_leave(&byte);
		SMLM_CHECK_EQ(unit, wrong, 0);
		SMLM_CHECK_EQ(unit, ready->signaled, 1);
		SMLM_CHECK_EQ(unit, uarte_model_interrupts() - before, 1);
	}
	give_up();
}

/*
 * A holder that ends and drops leaves the byte on the wire and no more; what arrives
 * goes on; and the next transfer is told of by its own end alone.
 */
static void
test_dropped(smlm_unit_t *unit)
{
	uint8_t bytes[ROOM];

	uarte_model_reset(false);
	begin(DROP);
	send_numbers(unit, ROOM);
	flow(1, 1);
	devices[WRITER].reset(&line.writer, DROP);
	fall_silent(NULL);
	check_taken(unit, 1, 1, 0);
	SMLM_CHECK_EQ(unit, send(NULL, bytes, sizeof(bytes)), 1);
	SMLM_CHECK_EQ(unit, devices[WRITER].ready->signaled, 1);

	/* The end meets the transfer's own, whose report waits behind a masked handler. */
	send_numbers(unit, 1);
	uarte_model_mask(true);
	SMLM_CHECK(unit, uarte_model_leave(bytes));
	devices[WRITER].reset(&line.writer, DROP);
	uarte_model_mask(false);
	devices[WRITER].ready->signaled = 0;
	send_numbers(unit, 2);
	SMLM_CHECK_EQ(unit, devices[WRITER].ready->signaled, 0);
	SMLM_CHECK_EQ(unit, send(NULL, bytes, sizeof(bytes)), 2);
	SMLM_CHECK_EQ(unit, devices[WRITER].ready->signaled, 1);
	give_up();
}

/* ------------------------------------------------------------- the quiet */

/*
 * An engine that is given up has a line that still writes and reads its memory.  It is
 * quiet once the receiver has stopped and was emptied and the transfer has left, and
 * writes the memory no more from then on.
 */
static void
test_given_up(smlm_unit_t *unit)
{
	typeof(line) left;
	uint8_t byte;

	uarte_model_reset(true);
	smlm_zephyr_serial_quiesce();
	SMLM_CHECK(unit, smlm_zephyr_line_quiet());
	for (uint32_t transfer = 0; transfer < 2; transfer++) {
		begin(DRAIN);
		SMLM_CHECK(unit, !smlm_zephyr_line_quiet());
		if (transfer != 0)
			send_numbers(unit, 100);
		flow(1, 5);
		smlm_zephyr_serial_quiesce();
		SMLM_CHECK(unit, !smlm_host_reads(&host));
		flow(6, 3);
		SMLM_CHECK_EQ(unit, line.reader.half.have, 0);
		SMLM_CHECK(unit, !smlm_zephyr_line_quiet());
		uarte_model_pass(3 * SILENCE);
		SMLM_CHECK_EQ(unit, host.knows, transfer == 0);
		for (uint32_t i = 0; transfer != 0 && i < 100; i++) {
			SMLM_CHECK(unit, !smlm_zephyr_line_quiet());
			SMLM_CHECK(unit, uarte_model_leave(&byte) && byte == i);
		}
		SMLM_CHECK(unit, host.knows);
		SMLM_CHECK(unit, !uarte_model_on());

		/* The arenas are another's from here on. */
		memset(&line.reader, LEFT, sizeof(line.reader));
		memset(&line.writer, LEFT, sizeof(line.writer));
		left = line;
		smlm_zephyr_serial_quiesce();
		flow(1, 2 * RING);
		SMLM_CHECK(unit, memcmp(&left, &line, sizeof(left)) == 0);
		line.reads = line.sends = false;

		/* The next engine finds nothing of it. */
		renew_reader(NULL, DROP_INPUT);
		fall_silent(NULL);
		check_taken(unit, 0, 0, 0);
		flow(77, 1);
		fall_silent(NULL);
		check_taken(unit, 1, 77, 0);
		give_up();
	}
	/* Given up while a damaged byte's stop is on its way. */
	begin(DRAIN);
	uarte_model_damage();
	smlm_zephyr_serial_quiesce();
	SMLM_CHECK(unit, !smlm_host_reads(&host));
	uarte_model_pass(3 * SILENCE);
	SMLM_CHECK(unit, host.knows && !uarte_model_on());
	give_up();
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_stream_cases),
	SMLM_UNIT_CASE(test_entries),
	SMLM_UNIT_CASE(test_pads),
	SMLM_UNIT_CASE(test_speeds),
	SMLM_UNIT_CASE(test_flow),
	SMLM_UNIT_CASE(test_flow_meanwhile),
	SMLM_UNIT_CASE(test_byte_at_silence),
	SMLM_UNIT_CASE(test_unasked_stop),
	SMLM_UNIT_CASE(test_late),
	SMLM_UNIT_CASE(test_damaged),
	SMLM_UNIT_CASE(test_damaged_meanwhile),
	SMLM_UNIT_CASE(test_held),
	SMLM_UNIT_CASE(test_dropped_input),
	SMLM_UNIT_CASE(test_random),
	SMLM_UNIT_CASE(test_transfer),
	SMLM_UNIT_CASE(test_dropped),
	SMLM_UNIT_CASE(test_given_up),
};

int
main(int argc, char *argv[])
{
	if (smlm_fake_init() != 0)
		return (1);
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
