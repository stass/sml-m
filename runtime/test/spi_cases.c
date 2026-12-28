/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The cases of the driver of parts on an SPI bus: spi_cases.h. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlm_kind_Spi_device.h"
#include "spi_cases.h"

enum {
	ANSWER = SMLM_KINDS_OPERATION_Spi_device_answer,
	EXCHANGE = SMLM_KINDS_OPERATION_Spi_device_exchange,
	EMPTY = SMLM_KINDS_ERROR_Spi_device_answer_Empty,
	UNAVAILABLE = SMLM_KINDS_ERROR_Spi_device_answer_Unavailable,
	BUSY = SMLM_KINDS_ERROR_Spi_device_exchange_Busy,
	TOO_LARGE = SMLM_KINDS_ERROR_Spi_device_exchange_TooLarge,
	FINISH = SMLM_KINDS_END_Spi_device_finish,
};

/* The part of a case that has one, and the other on its bus. */
enum { PART, OTHER };

/* How many turns a random run has. */
enum { TURNS = 2000 };

/* Ends the case, which failed, unless the condition holds. */
#define	REQUIRE(condition) do {						\
	if (!(condition))						\
		return ((uint32_t)__LINE__);				\
} while (0)

/* Ends the case where a part of it failed. */
#define	PASS(part) do {							\
	const uint32_t failed_at = (part);				\
									\
	if (failed_at != 0)						\
		return (failed_at);					\
} while (0)

/* -------------------------------------------------------- the bus at hand */

/*
 * One exchange: its number, by which its bytes are told from those of any
 * other, and how many go each way.
 */
typedef struct {
	uint32_t	number;
	uint32_t	count;
	uint32_t	wanted;
} exchange_t;

static uint8_t
sent_byte(const exchange_t *x, uint32_t at)
{
	return ((uint8_t)(x->number * 37 + at));
}

static uint8_t
reply_byte(const exchange_t *x, uint32_t at)
{
	return ((uint8_t)(x->number * 91 + 128 + at));
}

/* What the part has on its line while it is sent the bytes: no reply. */
static uint8_t
noise_byte(const exchange_t *x, uint32_t at)
{
	return ((uint8_t)~reply_byte(x, at));
}

/* Whether the driver signaled the part since this was asked last. */
static bool
signaled(const smlm_spi_t *b, uint32_t part)
{
	const bool is = b->device->ready[part].signaled != 0;

	b->device->ready[part].signaled = 0;
	return (is);
}

static void
reset(const smlm_spi_t *b, uint32_t part)
{
	b->device->reset(b->parts[part], FINISH);
}

/* What an opening answers: 0 where it lends. */
static uint32_t
open(const smlm_spi_t *b, uint32_t part, uint32_t operation, uint32_t wanted,
    smlm_lent_t *lent)
{
	return ((uint32_t)b->device->scopes[operation].open(b->parts[part],
	    wanted, 0, 0, lent));
}

static uint32_t
declines(const smlm_spi_t *b, uint32_t part, uint32_t operation,
    uint32_t status)
{
	smlm_lent_t lent;

	REQUIRE(open(b, part, operation, 1, &lent) == status);
	return (0);
}

/* A device with nothing to take that can start nothing yet either. */
static uint32_t
waits(const smlm_spi_t *b, uint32_t part)
{
	PASS(declines(b, part, EXCHANGE, BUSY));
	PASS(declines(b, part, ANSWER, EMPTY));
	return (0);
}

static uint32_t
lends_room(const smlm_spi_t *b, uint32_t part, const exchange_t *x,
    smlm_lent_t *lent)
{
	REQUIRE(open(b, part, EXCHANGE, x->wanted, lent) == 0);
	REQUIRE(lent->room != NULL && lent->length == b->room);
	return (0);
}

static void
accept(const smlm_spi_t *b, uint32_t part, const exchange_t *x, uint8_t *room)
{
	for (uint32_t i = 0; i < x->count; i++)
		room[i] = sent_byte(x, i);
	b->device->scopes[EXCHANGE].close(b->parts[part], x->count);
}

static uint32_t
starts(const smlm_spi_t *b, uint32_t part, const exchange_t *x)
{
	smlm_lent_t lent;

	PASS(lends_room(b, part, x, &lent));
	accept(b, part, x, lent.room);
	return (0);
}

/* What the part has on its line, from the exchange's first clock on. */
static void
part_answers(const smlm_spi_t *b, const exchange_t *x)
{
	for (uint32_t i = 0; i < x->count; i++)
		b->wire->answers[i] = noise_byte(x, i);
	for (uint32_t i = 0; i < x->wanted; i++)
		b->wire->answers[x->count + i] = reply_byte(x, i);
}

/*
 * The exchange of the part runs to its end: one transaction of that part alone,
 * the bytes that its program wrote and a zero for each byte wanted, or for an
 * exchange of nothing a wire that did not move.
 */
static uint32_t
finishes(const smlm_spi_t *b, uint32_t part, const exchange_t *x)
{
	const smlm_spi_wire_t *wire = b->wire;
	const uint32_t rises = wire->rises;
	const bool moves = x->count + x->wanted > 0;
	const smlm_spi_transaction_t *t = &wire->last;

	REQUIRE(b->at_work());
	part_answers(b, x);
	b->finish();
	REQUIRE(wire->breach == SPI_WIRE_HOLDS);
	REQUIRE(wire->rises == rises + (moves ? 1 : 0));
	if (!moves)
		return (0);
	REQUIRE(t->part == part && t->count == x->count + x->wanted);
	for (uint32_t i = 0; i < t->count; i++)
		REQUIRE(t->sent[i] == (i < x->count ? sent_byte(x, i) : 0));
	return (0);
}

static uint32_t
lends_reply(const smlm_spi_t *b, uint32_t part, const exchange_t *x)
{
	smlm_lent_t lent;

	REQUIRE(open(b, part, ANSWER, 0, &lent) == 0);
	REQUIRE(lent.length == x->wanted);
	REQUIRE(lent.bytes != NULL);
	for (uint32_t i = 0; i < x->wanted; i++)
		REQUIRE(lent.bytes[i] == reply_byte(x, i));
	return (0);
}

static void
take(const smlm_spi_t *b, uint32_t part, const exchange_t *x)
{
	b->device->scopes[ANSWER].close(b->parts[part], x->wanted);
}

/* The part's exchange has replied: its program takes the reply, once. */
static uint32_t
replied(const smlm_spi_t *b, uint32_t part, const exchange_t *x)
{
	REQUIRE(signaled(b, part));
	PASS(declines(b, part, EXCHANGE, BUSY));
	PASS(lends_reply(b, part, x));
	take(b, part, x);
	PASS(declines(b, part, ANSWER, EMPTY));
	/* What a program does itself, it is not told of. */
	REQUIRE(!signaled(b, part));
	return (0);
}

/* The bus has nothing to do, and no part is selected. */
static uint32_t
rests(const smlm_spi_t *b)
{
	REQUIRE(!b->at_work() && smlm_spi_wire_rests(b->wire));
	return (0);
}

/* The part's exchange runs from its start to its reply, on a quiet bus. */
static uint32_t
runs(const smlm_spi_t *b, uint32_t part, const exchange_t *x)
{
	PASS(starts(b, part, x));
	PASS(finishes(b, part, x));
	PASS(rests(b));
	PASS(replied(b, part, x));
	return (0);
}

static uint32_t
begin(const smlm_spi_t *b)
{
	REQUIRE(b->room >= SPI_ROOM_LEAST && b->room <= SPI_ROOM_MOST);
	b->renew();
	for (uint32_t part = 0; part < SPI_PARTS; part++) {
		(void)signaled(b, part);
		PASS(declines(b, part, ANSWER, EMPTY));
		REQUIRE(!signaled(b, part));
	}
	PASS(rests(b));
	return (0);
}

/* --------------------------------------------------------------- the cases */

/* What each program sends reaches its own part, and the reply the program. */
static uint32_t
exchange_and_answer(const smlm_spi_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(runs(b, PART, &(exchange_t){ 1, 1, 2 }));
	PASS(runs(b, OTHER, &(exchange_t){ 2, 3, 1 }));
	PASS(runs(b, PART, &(exchange_t){ 3, b->room, b->room }));
	PASS(runs(b, OTHER, &(exchange_t){ 4, b->room, b->room }));
	return (0);
}

static uint32_t
sends_or_reads_alone(const smlm_spi_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(runs(b, PART, &(exchange_t){ 1, 4, 0 }));
	PASS(runs(b, PART, &(exchange_t){ 2, 0, 4 }));
	return (0);
}

/* An exchange of nothing has its answer, and the wire does not see it. */
static uint32_t
nothing_either_way(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t nothing = { 1, 0, 0 }, x = { 2, 1, 1 };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, PART, &nothing));
	PASS(waits(b, PART));
	PASS(starts(b, OTHER, &x));
	REQUIRE(b->clock(1) == 0);
	PASS(finishes(b, PART, &nothing));
	PASS(replied(b, PART, &nothing));
	PASS(finishes(b, OTHER, &x));
	PASS(replied(b, OTHER, &x));
	PASS(rests(b));
	return (0);
}

/* An error of the controller is told once, and the next exchange runs. */
static uint32_t
failure_told(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 3 };

	(void)seed;
	if (b->fail == NULL)
		return (0);
	PASS(begin(b));
	for (uint32_t at = 0; at <= x.count + x.wanted; at++) {
		PASS(starts(b, PART, &x));
		part_answers(b, &x);
		REQUIRE(b->clock(at) == at);
		b->fail();
		REQUIRE(b->wire->breach == SPI_WIRE_HOLDS);
		PASS(rests(b));
		REQUIRE(signaled(b, PART));
		PASS(declines(b, PART, EXCHANGE, BUSY));
		PASS(declines(b, PART, ANSWER, UNAVAILABLE));
		PASS(declines(b, PART, ANSWER, EMPTY));
		REQUIRE(!signaled(b, PART));
		PASS(runs(b, PART, &(exchange_t){ 10 + at, 2, 2 }));
	}
	return (0);
}

/* One exchange at a time, from the opening of its room to the taken reply. */
static uint32_t
busy_until_taken(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	PASS(lends_room(b, PART, &x, &lent));
	PASS(waits(b, PART));
	accept(b, PART, &x, lent.room);
	PASS(waits(b, PART));
	PASS(finishes(b, PART, &x));
	REQUIRE(signaled(b, PART));
	PASS(declines(b, PART, EXCHANGE, BUSY));
	PASS(lends_reply(b, PART, &x));
	PASS(waits(b, PART));
	take(b, PART, &x);
	PASS(runs(b, PART, &(exchange_t){ 2, 1, 1 }));
	return (0);
}

/* A count that no waiting mends has its own case, and leaves all as it was. */
static uint32_t
too_large(const smlm_spi_t *b, uint32_t seed)
{
	const uint32_t counts[] = { b->room + 1, INT32_MAX, UINT32_MAX,
	    (uint32_t)INT32_MIN };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(counts) / sizeof(counts[0]); i++)
		REQUIRE(open(b, PART, EXCHANGE, counts[i], &lent) == TOO_LARGE);
	PASS(rests(b));
	PASS(runs(b, PART, &(exchange_t){ 1, 1, b->room }));
	return (0);
}

/* A callback that fails sends nothing, and the device is free again. */
static uint32_t
discarded(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	PASS(lends_room(b, PART, &x, &lent));
	lent.room[0] = 0xff;
	b->device->scopes[EXCHANGE].discard(b->parts[PART]);
	PASS(rests(b));
	PASS(declines(b, PART, ANSWER, EMPTY));
	PASS(runs(b, PART, &x));
	return (0);
}

/*
 * The exchanges of two programs take turns, each with its own answer and at its
 * own part's clock.
 */
static uint32_t
in_turn(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 }, y = { 2, 2, 3 }, z = { 3, 1, 1 };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, PART, &x));
	PASS(starts(b, OTHER, &y));
	PASS(finishes(b, PART, &x));
	REQUIRE(!signaled(b, OTHER));
	PASS(replied(b, PART, &x));
	PASS(starts(b, PART, &z));
	PASS(finishes(b, OTHER, &y));
	PASS(finishes(b, PART, &z));
	PASS(replied(b, OTHER, &y));
	PASS(replied(b, PART, &z));
	PASS(rests(b));
	return (0);
}

/* A program that dawdles in a callback holds its own device, never the bus. */
static uint32_t
callback_holds_no_bus(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 2, 2 };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	PASS(lends_room(b, PART, &x, &lent));
	PASS(runs(b, OTHER, &(exchange_t){ 2, 1, 1 }));
	accept(b, PART, &x, lent.room);
	PASS(finishes(b, PART, &x));
	PASS(lends_reply(b, PART, &x));
	PASS(runs(b, OTHER, &(exchange_t){ 3, 1, 1 }));
	take(b, PART, &x);
	return (0);
}

/*
 * The holder ends at each byte of its exchange, before the first and behind the
 * last too, and also ends twice.  All of the exchange goes over the wire under
 * its select; until then the next holder is lent nothing and told nothing, and
 * then it is signaled once.  An exchange that waits for its turn never has it
 * where its holder has ended too, and else has it next.
 */
static uint32_t
finished_behind_its_holder(const smlm_spi_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 3, 2 }, y = { 2, 1, 2 }, z = { 3, 2, 1 };
	const uint32_t length = x.count + x.wanted;

	(void)seed;
	for (uint32_t i = 0; i < 2 * (length + 1); i++) {
		const bool both_end = i % 2 != 0;

		PASS(begin(b));
		PASS(starts(b, PART, &x));
		PASS(starts(b, OTHER, &y));
		part_answers(b, &x);
		REQUIRE(b->clock(i / 2) == i / 2);
		reset(b, PART);
		reset(b, PART);
		if (both_end)
			reset(b, OTHER);
		for (uint32_t at = i / 2; at < length; at++) {
			PASS(waits(b, PART));
			REQUIRE(b->clock(1) == 1);
		}
		REQUIRE(b->clock(1) == 0);
		PASS(waits(b, PART));
		REQUIRE(!signaled(b, PART));
		PASS(finishes(b, PART, &x));
		REQUIRE(signaled(b, PART) && !signaled(b, OTHER));
		PASS(declines(b, PART, ANSWER, EMPTY));
		REQUIRE(b->at_work() == !both_end);
		if (!both_end) {
			PASS(finishes(b, OTHER, &y));
			PASS(replied(b, OTHER, &y));
		}
		REQUIRE(!signaled(b, PART));
		PASS(runs(b, OTHER, &z));
		PASS(runs(b, PART, &z));
	}
	return (0);
}

/* What the holder of a part has there when it ends, off the wire. */
typedef enum {
	NOTHING,
	ROOM_LENT,
	REPLY_WAITS,
	REPLY_LENT,
	FAILURE_WAITS,
	HOLDINGS
} holding_t;

static uint32_t
lead(const smlm_spi_t *b, holding_t holding, const exchange_t *x)
{
	smlm_lent_t lent;

	if (holding == NOTHING)
		return (0);
	PASS(lends_room(b, PART, x, &lent));
	if (holding == ROOM_LENT)
		return (0);
	accept(b, PART, x, lent.room);
	if (holding == FAILURE_WAITS && b->fail != NULL)
		b->fail();
	else
		PASS(finishes(b, PART, x));
	if (holding == REPLY_LENT)
		PASS(lends_reply(b, PART, x));
	return (0);
}

/*
 * The next holder of a part meets nothing of the last one, whatever that had
 * there: no outcome, no byte, and room at once.
 */
static uint32_t
reset_whenever(const smlm_spi_t *b, uint32_t seed)
{
	(void)seed;
	for (holding_t holding = NOTHING; holding < HOLDINGS; holding++) {
		PASS(begin(b));
		PASS(lead(b, holding, &(exchange_t){ 1, 3, 4 }));
		(void)signaled(b, PART);
		reset(b, PART);
		reset(b, PART);
		REQUIRE(!signaled(b, PART));
		PASS(declines(b, PART, ANSWER, EMPTY));
		PASS(runs(b, PART, &(exchange_t){ 2, 1, 4 }));
	}
	return (0);
}

/* ------------------------------------------------------------ a random run */

/* Where the exchange of a part is, as the run knows it. */
typedef enum {
	FREE,
	WRITING,		/* room is lent */
	WAITING,
	RUNNING,
	REPLIED,
	READING,		/* the reply is lent */
	FAILED,
	LEAVING			/* nobody's, and on the wire */
} phase_t;

typedef struct {
	phase_t		phase;
	exchange_t	x;
	uint8_t		*room;
} part_t;

typedef struct {
	const smlm_spi_t	*bus;
	uint32_t		 seed;
	uint32_t		 numbers;	/* of exchanges, handed out */
	part_t			 parts[SPI_PARTS];
} run_t;

static uint32_t
draw(uint32_t *seed, uint32_t below)
{
	*seed ^= *seed << 13;
	*seed ^= *seed >> 17;
	*seed ^= *seed << 5;
	return ((*seed >> 8) % below);
}

/* The part whose exchange is on the wire, or SPI_PARTS. */
static uint32_t
wire_of(const run_t *run)
{
	uint32_t at = 0;

	while (at < SPI_PARTS && run->parts[at].phase != RUNNING &&
	    run->parts[at].phase != LEAVING)
		at++;
	return (at);
}

/* The one that waits starts where nothing is on the wire. */
static void
give_turn(run_t *run)
{
	if (wire_of(run) != SPI_PARTS)
		return;
	for (uint32_t i = 0; i < SPI_PARTS; i++) {
		if (run->parts[i].phase == WAITING) {
			run->parts[i].phase = RUNNING;
			return;
		}
	}
}

/* The part's program tries both operations and goes on where it can. */
static uint32_t
program_acts(run_t *run, uint32_t part)
{
	const smlm_spi_t *b = run->bus;
	part_t *p = &run->parts[part];
	smlm_lent_t lent;

	if (p->phase != FREE)
		PASS(declines(b, part, EXCHANGE, BUSY));
	switch (p->phase) {
	case FREE:
		p->x = (exchange_t){ ++run->numbers,
		    draw(&run->seed, b->room + 1),
		    draw(&run->seed, b->room + 1) };
		if (draw(&run->seed, 8) == 0)
			p->x.count = p->x.wanted = 0;
		PASS(declines(b, part, ANSWER, EMPTY));
		PASS(lends_room(b, part, &p->x, &lent));
		p->room = lent.room;
		p->phase = WRITING;
		break;
	case WRITING:
		PASS(declines(b, part, ANSWER, EMPTY));
		if (draw(&run->seed, 4) == 0) {
			b->device->scopes[EXCHANGE].discard(b->parts[part]);
			p->phase = FREE;
			break;
		}
		accept(b, part, &p->x, p->room);
		p->phase = WAITING;
		give_turn(run);
		break;
	case REPLIED:
		PASS(lends_reply(b, part, &p->x));
		p->phase = READING;
		break;
	case READING:
		PASS(declines(b, part, ANSWER, EMPTY));
		take(b, part, &p->x);
		p->phase = FREE;
		break;
	case FAILED:
		PASS(declines(b, part, ANSWER, UNAVAILABLE));
		p->phase = FREE;
		break;
	case WAITING:
	case RUNNING:
	case LEAVING:
		PASS(declines(b, part, ANSWER, EMPTY));
		break;
	}
	return (0);
}

/* The exchange on the wire goes on or comes to an end, of which it is told. */
static uint32_t
controller_acts(run_t *run)
{
	const smlm_spi_t *b = run->bus;
	const uint32_t part = wire_of(run);
	part_t *p = &run->parts[part];

	if (part == SPI_PARTS)
		return (0);
	part_answers(b, &p->x);
	if (draw(&run->seed, 2) == 0) {
		(void)b->clock(draw(&run->seed, b->room));
		return (0);
	}
	if (b->fail != NULL && p->x.count + p->x.wanted > 0 &&
	    draw(&run->seed, 4) == 0) {
		b->fail();
		p->phase = p->phase == RUNNING ? FAILED : FREE;
	} else {
		PASS(finishes(b, part, &p->x));
		p->phase = p->phase == RUNNING ? REPLIED : FREE;
	}
	give_turn(run);
	REQUIRE(signaled(b, part));
	return (0);
}

static void
holder_ends(run_t *run, uint32_t part)
{
	part_t *p = &run->parts[part];

	reset(run->bus, part);
	p->phase = p->phase == RUNNING || p->phase == LEAVING ? LEAVING : FREE;
}

/*
 * Two programs, their bus and the ends of their holders, in any order: every
 * accepted exchange is on the wire once at most and whole, has the one answer
 * that it came to, and is told of; no two selects are low at once; and no
 * signal comes without a cause.
 */
static uint32_t
at_random(const smlm_spi_t *b, uint32_t seed)
{
	run_t run = { .bus = b, .seed = seed | 1 };

	PASS(begin(b));
	for (uint32_t turn = 0; turn < TURNS; turn++) {
		const uint32_t what = draw(&run.seed, 32);
		const uint32_t part = what % SPI_PARTS;

		if (what < 2)
			holder_ends(&run, part);
		else if (what < 20)
			PASS(program_acts(&run, part));
		else
			PASS(controller_acts(&run));
		REQUIRE(b->at_work() == (wire_of(&run) != SPI_PARTS));
		REQUIRE(b->wire->breach == SPI_WIRE_HOLDS);
		for (uint32_t i = 0; i < SPI_PARTS; i++)
			REQUIRE(!signaled(b, i));
	}
	return (0);
}

const smlm_spi_case_t smlm_spi_cases[SMLM_SPI_CASES] = {
	{ "exchange_and_answer", exchange_and_answer },
	{ "sends_or_reads_alone", sends_or_reads_alone },
	{ "nothing_either_way", nothing_either_way },
	{ "failure_told", failure_told },
	{ "busy_until_taken", busy_until_taken },
	{ "too_large", too_large },
	{ "discarded", discarded },
	{ "in_turn", in_turn },
	{ "callback_holds_no_bus", callback_holds_no_bus },
	{ "finished_behind_its_holder", finished_behind_its_holder },
	{ "reset_whenever", reset_whenever },
	{ "at_random", at_random },
};
