/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The cases of the driver of parts on an I2C bus: i2c_cases.h. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "i2c_cases.h"
#include "smlm_kind_I2c_device.h"

enum {
	ANSWER = SMLM_KINDS_OPERATION_I2c_device_answer,
	EXCHANGE = SMLM_KINDS_OPERATION_I2c_device_exchange,
	EMPTY = SMLM_KINDS_ERROR_I2c_device_answer_Empty,
	NO_ANSWER = SMLM_KINDS_ERROR_I2c_device_answer_NoAnswer,
	TIMEOUT = SMLM_KINDS_ERROR_I2c_device_answer_Timeout,
	UNAVAILABLE = SMLM_KINDS_ERROR_I2c_device_answer_Unavailable,
	BUSY = SMLM_KINDS_ERROR_I2c_device_exchange_Busy,
	TOO_LARGE = SMLM_KINDS_ERROR_I2c_device_exchange_TooLarge,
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
 * One exchange: its number, by which its bytes are told from those of any other,
 * and how many go each way.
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

static void *
state_of(const smlm_i2c_t *b, uint32_t part)
{
	return (b->parts[part]);
}

/* Whether the driver signaled the part since this was asked last. */
static bool
signaled(const smlm_i2c_t *b, uint32_t part)
{
	const bool is = b->device->ready[part].signaled != 0;

	b->device->ready[part].signaled = 0;
	return (is);
}

static void
reset(const smlm_i2c_t *b, uint32_t part)
{
	b->device->reset(state_of(b, part), 1);
}

/* What an opening answers: 0 where it lends. */
static uint32_t
open(const smlm_i2c_t *b, uint32_t part, uint32_t operation, uint32_t wanted,
    smlm_lent_t *lent)
{
	return ((uint32_t)b->device->scopes[operation].open(state_of(b, part),
	    wanted, 0, 0, lent));
}

static uint32_t
declines(const smlm_i2c_t *b, uint32_t part, uint32_t operation,
    uint32_t status)
{
	smlm_lent_t lent;

	REQUIRE(open(b, part, operation, 1, &lent) == status);
	return (0);
}

/* A device with nothing to take that can start nothing yet either. */
static uint32_t
waits(const smlm_i2c_t *b, uint32_t part)
{
	PASS(declines(b, part, EXCHANGE, BUSY));
	PASS(declines(b, part, ANSWER, EMPTY));
	return (0);
}

static uint32_t
lends_room(const smlm_i2c_t *b, uint32_t part, const exchange_t *x,
    smlm_lent_t *lent)
{
	REQUIRE(open(b, part, EXCHANGE, x->wanted, lent) == 0);
	REQUIRE(lent->room != NULL && lent->length == b->room);
	return (0);
}

static void
accept(const smlm_i2c_t *b, uint32_t part, const exchange_t *x, uint8_t *room)
{
	for (uint32_t i = 0; i < x->count; i++)
		room[i] = sent_byte(x, i);
	b->device->scopes[EXCHANGE].close(state_of(b, part), x->count);
}

static uint32_t
starts(const smlm_i2c_t *b, uint32_t part, const exchange_t *x)
{
	smlm_lent_t lent;

	PASS(lends_room(b, part, x, &lent));
	accept(b, part, x, lent.room);
	return (0);
}

static uint32_t
nothing_at_work(const smlm_i2c_t *b)
{
	smlm_i2c_wire_t wire;

	REQUIRE(!b->at_work(&wire));
	return (0);
}

/* The hardware is at the part's exchange, just as its program asked for it. */
static uint32_t
at_work(const smlm_i2c_t *b, uint32_t part, const exchange_t *x)
{
	smlm_i2c_wire_t wire;

	REQUIRE(b->at_work(&wire));
	REQUIRE(wire.address == b->addresses[part]);
	REQUIRE(wire.count == x->count && wire.wanted == x->wanted);
	/* Another controller could get in there, and move the part's register. */
	REQUIRE(!wire.stopped);
	for (uint32_t i = 0; i < x->count; i++)
		REQUIRE(wire.bytes[i] == sent_byte(x, i));
	return (0);
}

/* The hardware ends the exchange, with count bytes of its reply. */
static void
finish(const smlm_i2c_t *b, const exchange_t *x, smlm_i2c_end_t how,
    uint32_t count)
{
	uint8_t bytes[I2C_ROOM_MOST];

	for (uint32_t i = 0; i < count; i++)
		bytes[i] = reply_byte(x, i);
	b->finish(how, bytes, count);
}

static void
reply(const smlm_i2c_t *b, const exchange_t *x)
{
	finish(b, x, I2C_REPLIES, x->wanted);
}

static uint32_t
lends_reply(const smlm_i2c_t *b, uint32_t part, const exchange_t *x)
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
take(const smlm_i2c_t *b, uint32_t part, const exchange_t *x)
{
	b->device->scopes[ANSWER].close(state_of(b, part), x->wanted);
}

/* The part's exchange has replied: its program takes the reply, once. */
static uint32_t
replied(const smlm_i2c_t *b, uint32_t part, const exchange_t *x)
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

/* The part's exchange runs from its start to its reply, on a quiet bus. */
static uint32_t
runs(const smlm_i2c_t *b, uint32_t part, const exchange_t *x)
{
	PASS(starts(b, part, x));
	PASS(at_work(b, part, x));
	reply(b, x);
	PASS(replied(b, part, x));
	PASS(nothing_at_work(b));
	return (0);
}

static uint32_t
begin(const smlm_i2c_t *b)
{
	REQUIRE(b->room >= I2C_ROOM_LEAST && b->room <= I2C_ROOM_MOST);
	b->renew();
	for (uint32_t part = 0; part < I2C_PARTS; part++) {
		(void)signaled(b, part);
		PASS(declines(b, part, ANSWER, EMPTY));
		REQUIRE(!signaled(b, part));
	}
	PASS(nothing_at_work(b));
	return (0);
}

/* --------------------------------------------------------------- the cases */

/* What each program sends reaches its own part, and the reply the program. */
static uint32_t
exchange_and_answer(const smlm_i2c_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(runs(b, PART, &(exchange_t){ 1, 1, 2 }));
	PASS(runs(b, OTHER, &(exchange_t){ 2, 3, 1 }));
	PASS(runs(b, PART, &(exchange_t){ 3, b->room, b->room }));
	return (0);
}

static uint32_t
sends_or_reads_alone(const smlm_i2c_t *b, uint32_t seed)
{
	(void)seed;
	PASS(begin(b));
	PASS(runs(b, PART, &(exchange_t){ 1, 4, 0 }));
	PASS(runs(b, PART, &(exchange_t){ 2, 0, 4 }));
	return (0);
}

/* An exchange of nothing has its answer, whether or not the wire sees it. */
static uint32_t
nothing_either_way(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 0, 0 };
	smlm_i2c_wire_t wire;

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, PART, &x));
	if (b->at_work(&wire)) {
		PASS(at_work(b, PART, &x));
		reply(b, &x);
	}
	PASS(replied(b, PART, &x));
	PASS(nothing_at_work(b));
	PASS(runs(b, PART, &(exchange_t){ 2, 1, 1 }));
	return (0);
}

/* Each way to fail is told as itself, once, and the next exchange runs. */
static uint32_t
failures_told(const smlm_i2c_t *b, uint32_t seed)
{
	static const struct {
		smlm_i2c_end_t	how;
		uint32_t	count;
		uint32_t	status;
	} failures[] = {
		{ I2C_NO_PART, 0, NO_ANSWER },
		{ I2C_REFUSES, 0, NO_ANSWER },
		{ I2C_BREAKS_OFF, 0, UNAVAILABLE },
		{ I2C_BREAKS_OFF, 1, UNAVAILABLE } };
	const exchange_t x = { 1, 1, 3 };

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(failures) / sizeof(failures[0]); i++) {
		PASS(starts(b, PART, &x));
		finish(b, &x, failures[i].how, failures[i].count);
		REQUIRE(signaled(b, PART));
		PASS(declines(b, PART, EXCHANGE, BUSY));
		PASS(declines(b, PART, ANSWER, failures[i].status));
		PASS(declines(b, PART, ANSWER, EMPTY));
		REQUIRE(!signaled(b, PART));
		PASS(runs(b, PART, &(exchange_t){ 10 + i, 2, 2 }));
	}
	return (0);
}

/*
 * A part that was cut off within a byte, as by a restart of the board during a reading,
 * costs the next exchange time and nothing else.  One that its holder has given up by
 * then never reaches the wire, and the next one does.
 */
static uint32_t
held_data_line(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 }, y = { 2, 2, 1 };

	(void)seed;
	if (b->hold_data == NULL)
		return (0);
	PASS(begin(b));
	b->hold_data();
	PASS(starts(b, PART, &x));
	PASS(nothing_at_work(b));
	PASS(waits(b, PART));
	b->wait(I2C_A_RECOVERY);
	PASS(at_work(b, PART, &x));
	reply(b, &x);
	PASS(replied(b, PART, &x));

	b->hold_data();
	PASS(starts(b, PART, &x));
	reset(b, PART);
	PASS(starts(b, OTHER, &y));
	b->wait(I2C_A_RECOVERY);
	PASS(at_work(b, OTHER, &y));
	reply(b, &y);
	PASS(replied(b, OTHER, &y));
	PASS(declines(b, PART, ANSWER, EMPTY));
	return (0);
}

/* One exchange at a time, from the opening of its room to the taken reply. */
static uint32_t
busy_until_taken(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	PASS(lends_room(b, PART, &x, &lent));
	PASS(waits(b, PART));
	accept(b, PART, &x, lent.room);
	PASS(waits(b, PART));
	reply(b, &x);
	PASS(declines(b, PART, EXCHANGE, BUSY));
	PASS(lends_reply(b, PART, &x));
	PASS(waits(b, PART));
	take(b, PART, &x);
	PASS(runs(b, PART, &(exchange_t){ 2, 1, 1 }));
	return (0);
}

/* A count that no waiting mends has its own case, and leaves all as it was. */
static uint32_t
too_large(const smlm_i2c_t *b, uint32_t seed)
{
	const uint32_t counts[] = { b->room + 1, INT32_MAX, UINT32_MAX,
	    (uint32_t)INT32_MIN };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	for (uint32_t i = 0; i < sizeof(counts) / sizeof(counts[0]); i++)
		REQUIRE(open(b, PART, EXCHANGE, counts[i], &lent) == TOO_LARGE);
	PASS(nothing_at_work(b));
	PASS(runs(b, PART, &(exchange_t){ 1, 1, b->room }));
	return (0);
}

/* A callback that fails sends nothing, and the device is free again. */
static uint32_t
discarded(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	PASS(lends_room(b, PART, &x, &lent));
	lent.room[0] = 0xff;
	b->device->scopes[EXCHANGE].discard(state_of(b, PART));
	PASS(nothing_at_work(b));
	PASS(declines(b, PART, ANSWER, EMPTY));
	PASS(runs(b, PART, &x));
	return (0);
}

/*
 * A part that is silent is answered for, and holds its own next exchange back
 * until the bus let go: the reply that comes late reaches nobody.
 */
static uint32_t
timeout_until_quiet(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 4 };

	(void)seed;
	PASS(begin(b));
	for (uint32_t late = 0; late < 2; late++) {
		PASS(starts(b, PART, &x));
		b->wait(I2C_A_TURN);
		REQUIRE(signaled(b, PART));
		PASS(declines(b, PART, EXCHANGE, BUSY));
		PASS(declines(b, PART, ANSWER, TIMEOUT));
		REQUIRE(!signaled(b, PART));
		PASS(waits(b, PART));
		if (late == 1)
			reply(b, &x);
		else
			b->settle();
		REQUIRE(signaled(b, PART));
		PASS(nothing_at_work(b));
		PASS(runs(b, PART, &(exchange_t){ 2 + late, 1, 2 }));
	}
	/* The bus lets go before the program asks: the answer is the same. */
	PASS(starts(b, PART, &x));
	b->wait(I2C_A_TURN);
	b->settle();
	REQUIRE(signaled(b, PART));
	PASS(declines(b, PART, EXCHANGE, BUSY));
	PASS(declines(b, PART, ANSWER, TIMEOUT));
	PASS(runs(b, PART, &(exchange_t){ 9, 1, 2 }));
	return (0);
}

/* The exchanges of two programs take turns, each with its own answer. */
static uint32_t
in_turn(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 }, y = { 2, 2, 3 }, z = { 3, 1, 1 };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, PART, &x));
	PASS(starts(b, OTHER, &y));
	PASS(at_work(b, PART, &x));
	reply(b, &x);
	REQUIRE(!signaled(b, OTHER));
	PASS(at_work(b, OTHER, &y));
	PASS(replied(b, PART, &x));
	PASS(starts(b, PART, &z));
	PASS(at_work(b, OTHER, &y));
	reply(b, &y);
	PASS(at_work(b, PART, &z));
	reply(b, &z);
	PASS(replied(b, OTHER, &y));
	PASS(replied(b, PART, &z));
	return (0);
}

/* A part that is silent costs the other's program no exchange. */
static uint32_t
silent_neighbor(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 }, y = { 2, 2, 3 };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, PART, &x));
	PASS(starts(b, OTHER, &y));
	b->wait(I2C_A_TURN);
	REQUIRE(signaled(b, PART) && !signaled(b, OTHER));
	PASS(waits(b, OTHER));
	b->settle();
	PASS(at_work(b, OTHER, &y));
	reply(b, &y);
	PASS(replied(b, OTHER, &y));
	PASS(declines(b, PART, ANSWER, TIMEOUT));
	return (0);
}

/* An exchange whose time passed before its turn came never starts. */
static uint32_t
never_started(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, 2 }, y = { 2, 2, 3 };

	(void)seed;
	PASS(begin(b));
	PASS(starts(b, PART, &x));
	PASS(starts(b, OTHER, &y));
	b->wait(I2C_A_ROUND);
	REQUIRE(signaled(b, PART) && signaled(b, OTHER));
	PASS(declines(b, OTHER, ANSWER, TIMEOUT));
	b->settle();
	PASS(nothing_at_work(b));
	PASS(declines(b, PART, ANSWER, TIMEOUT));
	PASS(runs(b, OTHER, &(exchange_t){ 3, 1, 1 }));
	return (0);
}

/* A program that dawdles in a callback holds its own device, never the bus. */
static uint32_t
callback_holds_no_bus(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 2, 2 };
	smlm_lent_t lent;

	(void)seed;
	PASS(begin(b));
	PASS(lends_room(b, PART, &x, &lent));
	PASS(runs(b, OTHER, &(exchange_t){ 2, 1, 1 }));
	accept(b, PART, &x, lent.room);
	PASS(at_work(b, PART, &x));
	reply(b, &x);
	PASS(lends_reply(b, PART, &x));
	PASS(runs(b, OTHER, &(exchange_t){ 3, 1, 1 }));
	take(b, PART, &x);
	return (0);
}

/* What the holder of a part has there when it ends. */
typedef enum {
	NOTHING,
	ROOM_LENT,
	AT_WORK,
	REPLY_WAITS,
	REPLY_LENT,
	FAILURE_WAITS,
	TIMEOUT_WAITS,
	TIMEOUT_TAKEN,
	HOLDINGS
} holding_t;

static uint32_t
lead(const smlm_i2c_t *b, holding_t holding, const exchange_t *x)
{
	smlm_lent_t lent;

	if (holding == NOTHING)
		return (0);
	PASS(lends_room(b, PART, x, &lent));
	if (holding == ROOM_LENT)
		return (0);
	accept(b, PART, x, lent.room);
	if (holding == REPLY_WAITS || holding == REPLY_LENT)
		reply(b, x);
	if (holding == REPLY_LENT)
		PASS(lends_reply(b, PART, x));
	if (holding == FAILURE_WAITS)
		finish(b, x, I2C_NO_PART, 0);
	if (holding == TIMEOUT_WAITS || holding == TIMEOUT_TAKEN)
		b->wait(I2C_A_TURN);
	if (holding == TIMEOUT_TAKEN)
		PASS(declines(b, PART, ANSWER, TIMEOUT));
	return (0);
}

/*
 * The next holder of a part meets nothing of the last one, whatever that had
 * there, also where it ended twice: no outcome, no byte, and room once the bus
 * let go, of which it is told.
 */
static uint32_t
reset_whenever(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 3, 4 }, y = { 2, 1, 4 };

	(void)seed;
	for (uint32_t i = 0; i < 2 * HOLDINGS; i++) {
		const holding_t holding = (holding_t)(i / 2);
		const bool on_the_wire = holding == AT_WORK ||
		    holding == TIMEOUT_WAITS || holding == TIMEOUT_TAKEN;

		PASS(begin(b));
		PASS(lead(b, holding, &x));
		(void)signaled(b, PART);
		reset(b, PART);
		reset(b, PART);
		PASS(declines(b, PART, ANSWER, EMPTY));
		if (on_the_wire) {
			PASS(waits(b, PART));
			if (i % 2 == 0)
				b->settle();
			else
				reply(b, &x);
			REQUIRE(signaled(b, PART));
			PASS(declines(b, PART, ANSWER, EMPTY));
		}
		PASS(starts(b, PART, &y));
		finish(b, &y, I2C_BREAKS_OFF, 1);
		PASS(declines(b, PART, ANSWER, UNAVAILABLE));
		PASS(runs(b, PART, &(exchange_t){ 3, 1, 2 }));
	}
	/* One that waits for its turn never has it. */
	PASS(begin(b));
	PASS(starts(b, OTHER, &x));
	PASS(starts(b, PART, &y));
	reset(b, PART);
	reply(b, &x);
	PASS(nothing_at_work(b));
	PASS(replied(b, OTHER, &x));
	PASS(runs(b, PART, &y));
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
	FAILED,			/* with the case that says it */
	TIMED_OUT,		/* untaken, and on the wire */
	LEAVING			/* nobody's, and on the wire */
} phase_t;

typedef struct {
	phase_t		phase;
	exchange_t	x;
	uint32_t	failure;
	uint8_t		*room;
} part_t;

typedef struct {
	const smlm_i2c_t	*bus;
	uint32_t		 seed;
	uint32_t		 numbers;	/* of exchanges, handed out */
	part_t			 parts[I2C_PARTS];
} run_t;

static uint32_t
draw(uint32_t *seed, uint32_t below)
{
	*seed ^= *seed << 13;
	*seed ^= *seed >> 17;
	*seed ^= *seed << 5;
	return ((*seed >> 8) % below);
}

static bool
on_wire(const part_t *p)
{
	return (p->phase == RUNNING || p->phase == TIMED_OUT ||
	    p->phase == LEAVING);
}

/* The part whose exchange is on the wire, or I2C_PARTS. */
static uint32_t
wire_of(const run_t *run)
{
	uint32_t at = 0;

	while (at < I2C_PARTS && !on_wire(&run->parts[at]))
		at++;
	return (at);
}

/* The one that waits starts where nothing is on the wire. */
static void
give_turn(run_t *run)
{
	if (wire_of(run) != I2C_PARTS)
		return;
	for (uint32_t i = 0; i < I2C_PARTS; i++) {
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
	const smlm_i2c_t *b = run->bus;
	part_t *p = &run->parts[part];
	smlm_lent_t lent;

	if (p->phase != FREE)
		PASS(declines(b, part, EXCHANGE, BUSY));
	switch (p->phase) {
	case FREE:
		p->x = (exchange_t){ ++run->numbers,
		    draw(&run->seed, b->room + 1),
		    draw(&run->seed, b->room + 1) };
		/* The wire need not see an exchange of nothing. */
		if (p->x.count == 0 && p->x.wanted == 0)
			p->x.wanted = 1;
		PASS(declines(b, part, ANSWER, EMPTY));
		PASS(lends_room(b, part, &p->x, &lent));
		p->room = lent.room;
		p->phase = WRITING;
		break;
	case WRITING:
		PASS(declines(b, part, ANSWER, EMPTY));
		if (draw(&run->seed, 4) == 0) {
			b->device->scopes[EXCHANGE].discard(state_of(b, part));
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
		PASS(declines(b, part, ANSWER, p->failure));
		p->phase = FREE;
		break;
	case TIMED_OUT:
		PASS(declines(b, part, ANSWER, TIMEOUT));
		p->phase = LEAVING;
		break;
	case WAITING:
	case RUNNING:
	case LEAVING:
		PASS(declines(b, part, ANSWER, EMPTY));
		break;
	}
	return (0);
}

/* The exchange on the wire comes to an end, of which its program is told. */
static uint32_t
exchange_ends(run_t *run, uint32_t part)
{
	static const uint32_t failures[] = { [I2C_NO_PART] = NO_ANSWER,
	    [I2C_REFUSES] = NO_ANSWER, [I2C_BREAKS_OFF] = UNAVAILABLE };
	const smlm_i2c_t *b = run->bus;
	part_t *p = &run->parts[part];
	smlm_i2c_end_t how = (smlm_i2c_end_t)draw(&run->seed, 4);
	uint32_t count = 0;

	if (how == I2C_REFUSES && p->x.count == 0)
		how = I2C_NO_PART;
	if (p->phase != RUNNING && draw(&run->seed, 2) == 0) {
		b->settle();
	} else {
		if (how == I2C_REPLIES)
			count = p->x.wanted;
		else if (how == I2C_BREAKS_OFF && p->x.wanted > 0)
			count = draw(&run->seed, p->x.wanted);
		finish(b, &p->x, how, count);
	}
	if (p->phase == LEAVING) {
		p->phase = FREE;
	} else if (p->phase == RUNNING && how == I2C_REPLIES) {
		p->phase = REPLIED;
	} else {
		p->failure = p->phase == RUNNING ? failures[how] : TIMEOUT;
		p->phase = FAILED;
	}
	give_turn(run);
	REQUIRE(signaled(b, part));
	return (0);
}

static uint32_t
hardware_acts(run_t *run)
{
	const uint32_t part = wire_of(run);

	if (part == I2C_PARTS)
		return (0);
	if (run->parts[part].phase != RUNNING || draw(&run->seed, 4) != 0)
		return (exchange_ends(run, part));
	/* The other waits less than a round, so its time does not pass. */
	run->bus->wait(I2C_A_TURN);
	run->parts[part].phase = TIMED_OUT;
	REQUIRE(signaled(run->bus, part));
	return (0);
}

static void
holder_ends(run_t *run, uint32_t part)
{
	part_t *p = &run->parts[part];

	reset(run->bus, part);
	p->phase = on_wire(p) ? LEAVING : FREE;
}

/*
 * Two programs, their bus and the ends of their holders, in any order: every
 * accepted exchange is on the wire once at most, has the one answer that it came
 * to, and is told of; and no signal comes without a cause.
 */
static uint32_t
at_random(const smlm_i2c_t *b, uint32_t seed)
{
	run_t run = { .bus = b, .seed = seed | 1 };

	PASS(begin(b));
	for (uint32_t turn = 0; turn < TURNS; turn++) {
		const uint32_t what = draw(&run.seed, 32);
		const uint32_t part = what % I2C_PARTS;
		uint32_t wire;

		if (what < 2)
			holder_ends(&run, part);
		else if (what < 20)
			PASS(program_acts(&run, part));
		else
			PASS(hardware_acts(&run));
		wire = wire_of(&run);
		if (wire == I2C_PARTS)
			PASS(nothing_at_work(b));
		else
			PASS(at_work(b, wire, &run.parts[wire].x));
		for (uint32_t i = 0; i < I2C_PARTS; i++)
			REQUIRE(!signaled(b, i));
	}
	return (0);
}

/*
 * An engine that is given up with an exchange at the hardware and another that waits:
 * the first may still end whole, into the room that it had, the other never starts, and
 * the next engine's parts have nothing of either.  Then the same while a data line that
 * is held is being freed, where neither starts.
 */
static uint32_t
given_up(const smlm_i2c_t *b, uint32_t seed)
{
	const exchange_t x = { 1, 1, b->room }, waits_behind = { 2, 2, 1 };

	(void)seed;
	PASS(begin(b));
	for (uint32_t ends = 0; ends < 2; ends++) {
		PASS(starts(b, PART, &x));
		PASS(starts(b, OTHER, &waits_behind));
		PASS(at_work(b, PART, &x));
		reset(b, PART);
		reset(b, OTHER);
		if (ends == 1)
			reply(b, &x);
		PASS(begin(b));
		PASS(runs(b, OTHER, &(exchange_t){ 3, 1, b->room }));
		PASS(runs(b, PART, &(exchange_t){ 4, b->room, 1 }));
	}
	if (b->hold_data == NULL)
		return (0);
	b->hold_data();
	PASS(starts(b, PART, &x));
	PASS(starts(b, OTHER, &waits_behind));
	PASS(nothing_at_work(b));
	PASS(begin(b));
	PASS(runs(b, OTHER, &(exchange_t){ 5, 1, 1 }));
	return (0);
}

const smlm_i2c_case_t smlm_i2c_cases[SMLM_I2C_CASES] = {
	{ "exchange_and_answer", exchange_and_answer },
	{ "sends_or_reads_alone", sends_or_reads_alone },
	{ "nothing_either_way", nothing_either_way },
	{ "failures_told", failures_told },
	{ "held_data_line", held_data_line },
	{ "busy_until_taken", busy_until_taken },
	{ "too_large", too_large },
	{ "discarded", discarded },
	{ "timeout_until_quiet", timeout_until_quiet },
	{ "in_turn", in_turn },
	{ "silent_neighbor", silent_neighbor },
	{ "never_started", never_started },
	{ "callback_holds_no_bus", callback_holds_no_bus },
	{ "reset_whenever", reset_whenever },
	{ "at_random", at_random },
	{ "given_up", given_up },
};
