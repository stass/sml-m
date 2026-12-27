/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The bus that several clients share, over a controller whose every transfer
 * ends by itself: its abort does nothing and it has no timer.  What the holder
 * of a device began on the wire is finished after the holder's end, and what
 * waited there never starts.  The test moves each byte of a transfer.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "bus.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* Two devices.  Each exchange sends SENT bytes and gets WANTED back. */
enum { FIRST, SECOND, CLIENTS };
enum { SENT = 3, WANTED = 2, LENGTH = SENT + WANTED, ROOM = 4 };

static uint8_t bytes[CLIENTS][ROOM];
static smlm_ready_t flags[CLIENTS];
static smlm_bus_client_t clients[CLIENTS];
static smlm_bus_t bus;

/* ---------------------------------------------------------- the controller */

/* A transfer moves its bytes to length, and then waits for its report. */
static struct {
	const smlm_bus_client_t	*at;	/* the transfer's client, or null */
	uint32_t		 length;
	uint32_t		 moved;
	uint8_t			 sent[SENT];	/* as they were on the wire */
	uint32_t		 starts[CLIENTS];
	uint32_t		 aborts;	/* that were asked for */
	uint64_t		 now;		/* a tick for each byte */
} wire;

static void
start(smlm_bus_t *b, const smlm_bus_client_t *client)
{
	(void)b;
	wire.at = client;
	wire.length = client->count + client->wanted;
	wire.moved = 0;
	wire.starts[client - clients]++;
}

static void
ignore_abort(smlm_bus_t *b)
{
	(void)b;
	wire.aborts++;
#ifdef SMLM_BUS_SEED_ABORT_CUTS
	/* Seeded fault: the transfer ends behind the byte that it is at. */
	wire.length = wire.moved;
#endif
}

static void
no_alarm(smlm_bus_t *b, uint64_t at)
{
	(void)b;
	(void)at;
}

static uint32_t
lock(smlm_bus_t *b)
{
	(void)b;
	return (0);
}

static void
unlock(smlm_bus_t *b, uint32_t before)
{
	(void)b;
	(void)before;
}

static const smlm_bus_driver_t controller = { .start = start,
	.abort = ignore_abort, .alarm = no_alarm, .lock = lock,
	.unlock = unlock };

/* What the part answers to a byte: no two exchanges have the same reply. */
static uint8_t
reply_to(uint8_t sent)
{
	return ((uint8_t)~sent);
}

/* The next byte goes out of the client's bytes, or comes into them. */
static void
move_byte(void)
{
	const uint32_t at = wire.moved++;

	if (at < SENT)
		wire.sent[at] = wire.at->bytes[at];
	else
		wire.at->bytes[at - SENT] = reply_to(wire.sent[at - SENT]);
	wire.now++;
}

static bool
moving(void)
{
	return (wire.at != NULL && wire.moved < wire.length);
}

static void
move_rest(void)
{
	while (moving())
		move_byte();
}

/* The transfer is over, and the next may be at the controller already. */
static void
report(void)
{
	wire.at = NULL;
	smlm_bus_report(&bus, 0, WANTED, wire.now);
}

/* ------------------------------------------------------------- the holders */

/* The exchanges accepted in a case, which are numbered from 1. */
static uint32_t exchanges;

/* No two exchanges send the same bytes, those of one client included. */
static uint8_t
byte_to_send(uint32_t number, uint32_t at)
{
	return ((uint8_t)(0x10 * number + at));
}

/* No operation reaches a bound of this bus, so none needs a timer. */
static void
bus_open(void)
{
	memset(&wire, 0, sizeof(wire));
	memset(flags, 0, sizeof(flags));
	exchanges = 0;
	for (uint32_t i = 0; i < CLIENTS; i++)
		clients[i] = (smlm_bus_client_t){ .bus = &bus,
		    .bytes = bytes[i], .ready = &flags[i], .size = ROOM,
		    .part = i };
	bus = (smlm_bus_t){ .driver = &controller, .clients = clients,
	    .client_count = CLIENTS, .turn_bound = UINT32_MAX,
	    .answer_bound = UINT32_MAX };
}

/* Starts an exchange of the client: what its opening answers. */
static uint32_t
exchange(uint32_t client)
{
	smlm_lent_t lent;
	const uint32_t answer = smlm_bus_lend_room(&clients[client], WANTED,
	    &lent);

	if (answer == SMLM_BUS_LENT) {
		exchanges++;
		for (uint32_t i = 0; i < SENT; i++)
			lent.room[i] = byte_to_send(exchanges, i);
		smlm_bus_accept(&clients[client], SENT, wire.now);
	}
	return (answer);
}

/* Whether the transfer has moved all of the exchange of that number. */
static bool
moved_whole(uint32_t number)
{
	for (uint32_t i = 0; i < SENT; i++)
		if (wire.sent[i] != byte_to_send(number, i))
			return (false);
	return (wire.moved == LENGTH);
}

/* Takes the client's reply: whether it is the one to that exchange. */
static bool
take_reply(uint32_t client, uint32_t number)
{
	smlm_lent_t lent;
	bool own;

	if (smlm_bus_lend_reply(&clients[client], &lent) != SMLM_BUS_LENT)
		return (false);
	own = lent.length == WANTED;
	for (uint32_t i = 0; own && i < WANTED; i++)
		own = lent.bytes[i] == reply_to(byte_to_send(number, i));
	smlm_bus_taken(&clients[client], lent.length);
	return (own);
}

static bool
nothing_to_take(uint32_t client)
{
	smlm_lent_t lent;

	return (smlm_bus_lend_reply(&clients[client], &lent) == SMLM_BUS_EMPTY);
}

static void
end_holder(uint32_t client)
{
#ifdef SMLM_BUS_SEED_WAITING_KEPT
	/* Seeded fault: a holder's end leaves its waiting exchange in line. */
	if (clients[client].state == SMLM_BUS_WAITING)
		return;
#endif
	smlm_bus_reset(&clients[client]);
}

/* --------------------------------------------------------------- the cases */

/*
 * The holder ends at each byte of its exchange, before the first and behind the
 * last too.  All of the exchange goes over the wire; until its report the next
 * holder is lent nothing, finds nothing to take and is not signaled.  The
 * report signals it, nothing after that does, and the other client has its turn
 * only then.
 */
static void
test_end_on_the_wire(smlm_unit_t *unit)
{
	for (uint32_t at = 0; at <= LENGTH; at++) {
		bus_open();
		SMLM_CHECK_EQ(unit, exchange(FIRST), SMLM_BUS_LENT);
		SMLM_CHECK_EQ(unit, exchange(SECOND), SMLM_BUS_LENT);
		while (wire.moved < at)
			move_byte();
		end_holder(FIRST);
		SMLM_CHECK_EQ(unit, wire.aborts, 1);

		for (;;) {
			SMLM_CHECK_EQ(unit, exchange(FIRST), SMLM_BUS_BUSY);
			SMLM_CHECK(unit, nothing_to_take(FIRST));
			SMLM_CHECK_EQ(unit, flags[FIRST].signaled, 0);
			SMLM_CHECK_EQ(unit, wire.starts[SECOND], 0);
			if (!moving())
				break;
			move_byte();
		}
		SMLM_CHECK(unit, moved_whole(1));
		report();
		SMLM_CHECK_EQ(unit, flags[FIRST].signaled, 1);
		SMLM_CHECK_EQ(unit, wire.starts[SECOND], 1);
		flags[FIRST].signaled = 0;

		/* The next holder has the outcome of its own exchange alone. */
		SMLM_CHECK(unit, nothing_to_take(FIRST));
		SMLM_CHECK_EQ(unit, exchange(FIRST), SMLM_BUS_LENT);
		move_rest();
		SMLM_CHECK(unit, moved_whole(2));
		report();
		SMLM_CHECK(unit, take_reply(SECOND, 2));
		SMLM_CHECK_EQ(unit, flags[FIRST].signaled, 0);
		move_rest();
		SMLM_CHECK(unit, moved_whole(3));
		report();
		SMLM_CHECK(unit, take_reply(FIRST, 3));
		SMLM_CHECK(unit, smlm_bus_quiet(&bus));
	}
}

/*
 * Both holders end, as those of one app do, at each byte of the first one's
 * exchange: that one is finished, and the one that waits never starts.
 */
static void
test_end_while_one_waits(smlm_unit_t *unit)
{
	for (uint32_t at = 0; at <= LENGTH; at++) {
		bus_open();
		SMLM_CHECK_EQ(unit, exchange(FIRST), SMLM_BUS_LENT);
		SMLM_CHECK_EQ(unit, exchange(SECOND), SMLM_BUS_LENT);
		while (wire.moved < at)
			move_byte();
		end_holder(FIRST);
		end_holder(SECOND);
		SMLM_CHECK(unit, !smlm_bus_quiet(&bus));

		move_rest();
		SMLM_CHECK(unit, moved_whole(1));
		report();
		SMLM_CHECK_EQ(unit, wire.starts[SECOND], 0);
		SMLM_CHECK(unit, smlm_bus_quiet(&bus));

		/* The next holder's exchange is the first that starts there. */
		SMLM_CHECK(unit, nothing_to_take(SECOND));
		SMLM_CHECK_EQ(unit, exchange(SECOND), SMLM_BUS_LENT);
		SMLM_CHECK_EQ(unit, wire.starts[SECOND], 1);
		move_rest();
		SMLM_CHECK(unit, moved_whole(3));
		report();
		SMLM_CHECK(unit, take_reply(SECOND, 3));
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_end_on_the_wire),
	SMLM_UNIT_CASE(test_end_while_one_waits),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
