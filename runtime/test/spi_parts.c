/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Parts on an SPI bus: the cases of every driver of an Spi.device, over the
 * driver of every port with a controller that the test plays, and over the
 * generated fake, whose script is what that driver answers; and what the driver
 * copies.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smlm_fake.h"
#include "smlm_kinds.h"
#include "smlm_kinds_fake.h"
#include "smlmicro.h"
#include "spi.h"
#include "spi_cases.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* ---------------------------------------------------------- the controller */

/* In nanoseconds, and in hertz: the clocks of the bus. */
enum { SELECT_TIME = 1000 };
enum { SLOWEST = 100000, FASTEST = 8000000 };

/* The parts' selects, by their entries in a board's table. */
static const uint32_t selects[SPI_PARTS] = { 9, 4 };

/* A line's rate and mode: the second part's is above the bus's fastest. */
static const struct {
	uint32_t	rate, mode;
} lines[SPI_PARTS] = { { 1000000, 0 }, { 20000000, 3 } };

static const smlm_bus_driver_t controller;
static smlm_bus_t unit_of_parts;
static smlm_spi_wire_t wire;

/* What a controller holds. */
static struct {
	const smlm_spi_part_t	*at;	/* the part of the transfer, or null */
	uint32_t		 length;	/* its bytes, each way */
	uint32_t		 clocked;	/* so far */
	bool			 begun;		/* its select fell */
	uint32_t		 rate;		/* as it is set */
	uint64_t		 now;
	bool			 locked;
	/* Where the bytes of the last transfer went out of and came into. */
	const uint8_t		*sent_from;
	uint8_t			*received_into;
} hardware;

/* The part of the wire with that select. */
static uint32_t
on_wire(const smlm_spi_part_t *part)
{
	uint32_t at = 0;

	while (selects[at] != part->client.part)
		at++;
#ifdef TEST_SPI_SEED_SELECTS_EXCHANGED
	/* Seeded fault: each part's select is the other's. */
	at = SPI_PARTS - 1 - at;
#endif
	return (at);
}

static void
attach(const smlm_spi_part_t *part)
{
	smlm_spi_wire_select(&wire, on_wire(part), true, hardware.now);
}

static void
start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	/* Two transfers at one time, or one that overruns: no hardware can. */
	if (unit != &unit_of_parts || hardware.at != NULL ||
	    client->count > client->size || client->wanted > client->size)
		abort();
	hardware.at = (const smlm_spi_part_t *)client;
	hardware.length = client->count + client->wanted;
#ifdef TEST_SPI_SEED_COUNT_IN_A_BYTE
	/* Seeded fault: a room of 256 bytes is none. */
	hardware.length = (uint8_t)client->count + (uint8_t)client->wanted;
#endif
	hardware.clocked = 0;
	hardware.begun = false;
}

#ifdef TEST_SPI_SEED_ABORT_CUTS
/* Seeded fault: a transfer whose holder has ended clocks no byte more. */
static void
cut(smlm_bus_t *unit)
{
	(void)unit;
	hardware.length = hardware.clocked;
}
#define	ABORT	cut
#else
#define	ABORT	smlm_spi_no_abort
#endif

static uint32_t
lock(smlm_bus_t *unit)
{
	(void)unit;
	if (hardware.locked)
		abort();
	hardware.locked = true;
	return (0);
}

static void
unlock(smlm_bus_t *unit, uint32_t before)
{
	(void)unit;
	(void)before;
	hardware.locked = false;
}

static const smlm_bus_driver_t controller = { .start = start,
	.abort = ABORT, .alarm = smlm_spi_no_alarm, .lock = lock,
	.unlock = unlock };

/* Sets the clock of the part, while every select is high. */
static void
set_clock(const smlm_spi_part_t *part)
{
#ifdef TEST_SPI_SEED_CLOCK_KEPT
	/* Seeded fault: the clock of the first part serves every other. */
	if (hardware.rate != 0)
		return;
#endif
	hardware.rate = part->rate;
#ifdef TEST_SPI_SEED_SLOWEST_CLOCK
	/* Seeded fault: every part has the slowest clock of the bus. */
	hardware.rate = SLOWEST;
#endif
	smlm_spi_wire_clock(&wire, hardware.rate, part->mode);
}

/* The select falls, all of them having been high for its time. */
static void
begin_transfer(void)
{
	hardware.begun = true;
#ifndef TEST_SPI_SEED_FALLS_AT_ONCE
	/* Left out by a seeded fault: the pause between two selects. */
	hardware.now += SELECT_TIME;
#endif
#ifndef TEST_SPI_SEED_CLOCK_SET_LATE
	set_clock(hardware.at);
#endif
#ifdef TEST_SPI_SEED_TWO_SELECTED
	/* Seeded fault: every select falls, the part's own a while later. */
	smlm_spi_wire_select(&wire, SPI_PARTS - 1 - on_wire(hardware.at), false,
	    hardware.now);
	hardware.now += SELECT_TIME;
#endif
	smlm_spi_wire_select(&wire, on_wire(hardware.at), false, hardware.now);
#ifdef TEST_SPI_SEED_CLOCK_SET_LATE
	/* Seeded fault: the clock changes once the part is selected. */
	set_clock(hardware.at);
#endif
#ifndef TEST_SPI_SEED_CLOCKED_AT_ONCE
	/* Left out by a seeded fault: the pause behind the select. */
	hardware.now += SELECT_TIME;
#endif
}

static void
clock_byte(void)
{
	const smlm_bus_client_t *client = &hardware.at->client;
	const uint32_t at = hardware.clocked++;
	const bool sends = at < client->count;
	const uint64_t from = hardware.now;
	uint32_t place = at - client->count;
	uint8_t arrived;

	if (sends)
		hardware.sent_from = client->bytes;
	hardware.now += UINT64_C(8000000000) / hardware.rate;
	arrived = smlm_spi_wire_byte(&wire, sends ? client->bytes[at] : 0, from,
	    hardware.now);
#ifdef TEST_SPI_SEED_REPLY_FROM_THE_FIRST_CLOCK
	/* Seeded fault: the reply is what arrives while bytes go out, too. */
	place = at;
	if (at >= client->wanted)
		return;
#else
	if (sends)
		return;
#endif
	hardware.received_into = client->bytes;
	client->bytes[place] = arrived;
}

/* The select rises, its time behind the last clock, and the end is reported. */
static void
end_transfer(uint32_t error)
{
	const smlm_spi_part_t *part = hardware.at;

#ifdef TEST_SPI_SEED_REPORTED_BEFORE_THE_RISE
	/* Seeded fault: the report comes while the part is still selected. */
	hardware.at = NULL;
	smlm_spi_report(&unit_of_parts, error);
#endif
	if (hardware.begun) {
#ifdef TEST_SPI_SEED_RISES_AT_THE_LAST_BYTE
		/* Seeded fault: a byte arrives before its last clock ends. */
		hardware.now -= 500000000 / hardware.rate;
#else
		hardware.now += SELECT_TIME;
#endif
		smlm_spi_wire_select(&wire, on_wire(part), true, hardware.now);
	}
#ifndef TEST_SPI_SEED_REPORTED_BEFORE_THE_RISE
	hardware.at = NULL;
	smlm_spi_report(&unit_of_parts, error);
#endif
}

/* ----------------------------------------------------- as a case plays it */

static bool
at_work(void)
{
	return (hardware.at != NULL);
}

static uint32_t
clock_bytes(uint32_t count)
{
	uint32_t moved = 0;

#ifdef TEST_SPI_SEED_NOTHING_CLOCKED
	/* Seeded fault: the clock of an exchange of nothing moves. */
	if (hardware.length == 0)
		(void)smlm_spi_wire_byte(&wire, 0, hardware.now, UINT64_MAX);
#endif
	while (moved < count && hardware.clocked < hardware.length) {
		if (!hardware.begun)
			begin_transfer();
		clock_byte();
		moved++;
	}
	return (moved);
}

static void
finish(void)
{
	(void)clock_bytes(UINT32_MAX);
#ifdef TEST_SPI_SEED_NOTHING_SELECTED
	/* Seeded fault: the select falls for an exchange of nothing. */
	if (!hardware.begun)
		begin_transfer();
#endif
	end_transfer(0);
}

static void
fail(void)
{
	end_transfer(SMLM_SPI_FAILED);
}

/* -------------------------------------------------------- places of storage */

/* What stands before a place and behind it, which nobody writes. */
enum { GUARD = 16, GUARD_BYTE = 0xA5 };

typedef struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t before[GUARD];
	alignas(SMLM_ARENA_ALIGN) uint8_t storage[sizeof(smlm_spi_part_t) +
	    SPI_ROOM_MOST + GUARD];
} place_t;

static place_t places[SPI_PARTS];

/* Makes the places of parts with that room, all zero, as a load does. */
static void
clear_places(uint32_t room)
{
	memset(places, GUARD_BYTE, sizeof(places));
	for (uint32_t i = 0; i < SPI_PARTS; i++)
		memset(places[i].storage, 0, sizeof(smlm_spi_part_t) + room);
}

static bool
guards_stand(uint32_t room)
{
	for (uint32_t i = 0; i < SPI_PARTS; i++)
		for (uint32_t at = 0; at < GUARD; at++)
			if (places[i].before[at] != GUARD_BYTE ||
			    places[i].storage[sizeof(smlm_spi_part_t) + room +
			    at] != GUARD_BYTE)
				return (false);
	return (true);
}

/* ------------------------------------------------------ the generated fake */

/*
 * A part behind the fake: the driver answers first, and the fake is handed that
 * as the next step of its script, so what a case sees is the fake's.
 */
typedef struct {
	smlm_fake_t		fake;
	smlm_fake_answer_t	step;
	void			*driven;
} faked_t;

static faked_t faked[SPI_PARTS];

static uint64_t
open_faked(uint32_t operation, faked_t *part, uint32_t first, uint32_t second,
    uint32_t third, smlm_lent_t *lent)
{
	part->step = (smlm_fake_answer_t){ .operation = operation };
	part->step.words = smlm_spi_scopes[operation].open(part->driven, first,
	    second, third, &part->step.lent);
	part->fake.script = &part->step;
	part->fake.steps = 1;
	part->fake.taken = 0;
	return (smlm_kinds_fakescopes_Spi_device[operation].open(&part->fake,
	    first, second, third, lent));
}

static uint64_t
open_answer(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	return (open_faked(SMLM_KINDS_OPERATION_Spi_device_answer, state,
	    first, second, third, lent));
}

static uint64_t
open_exchange(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	return (open_faked(SMLM_KINDS_OPERATION_Spi_device_exchange, state,
	    first, second, third, lent));
}

static void
close_faked(uint32_t operation, faked_t *part, uint32_t count)
{
	smlm_kinds_fakescopes_Spi_device[operation].close(&part->fake, count);
	smlm_spi_scopes[operation].close(part->driven, count);
}

static void
close_answer(void *state, uint32_t count)
{
	close_faked(SMLM_KINDS_OPERATION_Spi_device_answer, state, count);
}

static void
close_exchange(void *state, uint32_t count)
{
	close_faked(SMLM_KINDS_OPERATION_Spi_device_exchange, state, count);
}

static void
discard_exchange(void *state)
{
	enum { EXCHANGE = SMLM_KINDS_OPERATION_Spi_device_exchange };
	faked_t *part = state;

	smlm_kinds_fakescopes_Spi_device[EXCHANGE].discard(&part->fake);
	smlm_spi_scopes[EXCHANGE].discard(part->driven);
}

static void
reset_faked(void *state, uint32_t end)
{
	faked_t *part = state;

	smlm_fake_reset(&part->fake, end);
	smlm_bus_reset(part->driven, end);
}

static smlm_kinds_scopes_Spi_device_t faked_scopes = {
	[SMLM_KINDS_OPERATION_Spi_device_answer] = { .open = open_answer,
	    .close = close_answer },
	[SMLM_KINDS_OPERATION_Spi_device_exchange] = { .open = open_exchange,
	    .close = close_exchange, .discard = discard_exchange } };

/* --------------------------------------------------------------- the tests */

static smlm_ready_t ready[SPI_PARTS];

/* The entry of a bus with so much room for each part. */
#define	ENTRY(room)							\
	SMLM_SPI_ENTRY(0, "SPI", &unit_of_parts, attach, SPI_PARTS, ready, \
	    room, SLOWEST, FASTEST)
static const smlm_device_t buses[] = { ENTRY(SPI_ROOM_LEAST), ENTRY(13),
	ENTRY(SPI_ROOM_MOST) };

/* The bus that a run of cases is over. */
static smlm_spi_t under_test;
static smlm_device_t scripted;

/* The openings, closes and discards of every fake that no script foresaw. */
static uint32_t strays;

/*
 * The values of a binding are lent for the configuration alone, and written
 * over behind it.
 */
static void
configure_part(const smlm_device_t *entry, uint32_t part)
{
	int64_t values[SMLM_KINDS_PARAMETERS_Spi_device] = {
		[SMLM_KINDS_PARAMETER_Spi_device_mode] = lines[part].mode,
		[SMLM_KINDS_PARAMETER_Spi_device_rate] = lines[part].rate,
		[SMLM_KINDS_PARAMETER_Spi_device_select] = selects[part],
	};

	entry->configure(entry->state, &ready[part], places[part].storage,
	    values, NULL, SMLM_KINDS_END_Spi_device_finish);
	memset(values, GUARD_BYTE, sizeof(values));
}

static void
renew(void)
{
	memset(&hardware, 0, sizeof(hardware));
	memset(ready, 0, sizeof(ready));
	unit_of_parts = (smlm_bus_t)SMLM_SPI_UNIT(&controller);
	wire = (smlm_spi_wire_t){ .select_time = SELECT_TIME,
	    .ready = ready };
	clear_places(under_test.room);
	for (uint32_t i = 0; i < SPI_PARTS; i++) {
		wire.rates[i] = lines[i].rate < FASTEST ? lines[i].rate :
		    FASTEST;
		wire.modes[i] = lines[i].mode;
		strays += faked[i].fake.strays;
		faked[i] = (faked_t){ .driven = places[i].storage };
		configure_part(under_test.device, i);
	}
}

/* Runs the cases with small, odd and large room, the random one by seeds. */
static void
run_cases(smlm_unit_t *unit, bool through_the_fake)
{
	for (uint32_t i = 0; i < COUNT(buses) * SMLM_SPI_CASES; i++) {
		const smlm_spi_case_t *c = &smlm_spi_cases[i % SMLM_SPI_CASES];
		const smlm_device_t *bus = &buses[i / SMLM_SPI_CASES];

		scripted = *bus;
		if (through_the_fake) {
			scripted.scopes = faked_scopes;
			scripted.reset = reset_faked;
		}
		under_test = (smlm_spi_t){ .device = &scripted,
		    .room = ((const smlm_spi_bus_t *)bus->state)->room,
		    .wire = &wire, .renew = renew, .at_work = at_work,
		    .clock = clock_bytes, .finish = finish, .fail = fail };
		for (uint32_t part = 0; part < SPI_PARTS; part++)
			under_test.parts[part] = through_the_fake ?
			    (void *)&faked[part] : places[part].storage;
		for (uint32_t seed = 1; seed <= 20; seed++) {
			const uint32_t line = c->run(&under_test, seed);

			if (line != 0) {
				smlm_unit_fail(unit, "spi_cases.c", (int)line,
				    c->name);
				printf("the wire: %s\n",
				    smlm_spi_breach_name(wire.breach));
			}
			SMLM_CHECK_EQ(unit, line, 0);
			SMLM_CHECK(unit, guards_stand(under_test.room));
			renew();
			SMLM_CHECK_EQ(unit, strays, 0);
		}
	}
}

static void
test_driver(smlm_unit_t *unit)
{
	run_cases(unit, false);
}

static void
test_fake(smlm_unit_t *unit)
{
	run_cases(unit, true);
}

/*
 * Nothing is copied between a program and the wire: what the builder is lent is
 * the room of the part's place, the transfer sends from there and receives into
 * it, and there the reply is lent.
 */
static void
test_nothing_copied(smlm_unit_t *unit)
{
	const smlm_scope_t *answer =
	    &smlm_spi_scopes[SMLM_KINDS_OPERATION_Spi_device_answer];
	const smlm_scope_t *exchange =
	    &smlm_spi_scopes[SMLM_KINDS_OPERATION_Spi_device_exchange];
	const uint32_t counts[] = { 1, SPI_ROOM_MOST };
	void *part = places[0].storage;
	const uint8_t *room = places[0].storage + sizeof(smlm_spi_part_t);
	smlm_lent_t lent;

	under_test = (smlm_spi_t){ .device = &buses[COUNT(buses) - 1],
	    .room = SPI_ROOM_MOST };
	for (uint32_t i = 0; i < COUNT(counts); i++) {
		renew();
		SMLM_CHECK(unit,
		    exchange->open(part, counts[i], 0, 0, &lent) == 0);
		SMLM_CHECK(unit, lent.room == room);
		memset(lent.room, 1, counts[i]);
		exchange->close(part, counts[i]);
		finish();
		SMLM_CHECK(unit, hardware.sent_from == room);
		SMLM_CHECK(unit, hardware.received_into == room);
		SMLM_CHECK(unit, answer->open(part, 0, 0, 0, &lent) == 0);
		SMLM_CHECK(unit, lent.bytes == room);
		answer->close(part, counts[i]);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_driver),
	SMLM_UNIT_CASE(test_fake),
	SMLM_UNIT_CASE(test_nothing_copied),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
