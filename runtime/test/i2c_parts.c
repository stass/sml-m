/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Parts on an I2C bus: the cases of every driver of an I2c.device, over the
 * driver of every port with a controller that the test plays; and over the
 * generated fake, whose script is what that driver answers.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "i2c.h"
#include "i2c_cases.h"
#include "i2c_engine.h"
#include "smlm_fake.h"
#include "smlm_kinds.h"
#include "smlm_kinds_fake.h"
#include "smlmicro.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* ---------------------------------------------------------- the controller */

/* An exchange has TURN ticks at the hardware, and an abort takes none. */
enum { TURN = 100, ROUND = I2C_PARTS * TURN };

static smlm_ready_t ready[I2C_PARTS];
static const smlm_bus_driver_t controller;
static smlm_bus_t bus = { .driver = &controller, .turn_bound = TURN,
	.answer_bound = ROUND };

/* The bytes of a part's room. */
static uint32_t room;

/* What a controller and a timer hold. */
static struct {
	const smlm_bus_client_t	*at;	/* the client of the transfer, or null */
	smlm_i2c_wire_t		 wire;
	bool			 aborting;
	uint64_t		 alarm;
	uint64_t		 now;
	bool			 locked;
} hardware;

/* Whether the controller can send an address without a byte. */
static bool sends_address_alone;

uint64_t
smlm_i2c_now(void)
{
	return (hardware.now);
}

static void
start(smlm_bus_t *b, const smlm_bus_client_t *client)
{
	/* Two transfers at one time, or one that overruns: no hardware can. */
	if (b != &bus || hardware.at != NULL || client->count > client->size ||
	    client->wanted > client->size)
		abort();
	hardware.at = client;
	hardware.aborting = false;
	hardware.wire = (smlm_i2c_wire_t){ .address = client->part,
	    .count = client->count, .wanted = client->wanted };
	memcpy(hardware.wire.bytes, client->bytes, client->count);
}

static void
stop(smlm_bus_t *b)
{
	if (b != &bus || hardware.at == NULL || hardware.aborting)
		abort();
	hardware.aborting = true;
}

static void
set_alarm(smlm_bus_t *b, uint64_t at)
{
	(void)b;
	hardware.alarm = at;
}

static uint32_t
lock(smlm_bus_t *b)
{
	(void)b;
	if (hardware.locked)
		abort();
	hardware.locked = true;
	return (0);
}

static void
unlock(smlm_bus_t *b, uint32_t before)
{
	(void)b;
	(void)before;
	hardware.locked = false;
}

static const smlm_bus_driver_t controller = { .start = start, .abort = stop,
	.alarm = set_alarm, .lock = lock, .unlock = unlock };

/* The hardware is done with the client's bytes, and says so. */
static void
report(uint32_t error)
{
#ifdef TEST_I2C_SEED_WRITES_BEHIND_REPORT
	/* Seeded fault: a last byte of each transfer comes behind its report. */
	static uint8_t *behind;

	if (behind != NULL)
		*behind = 0;
	behind = hardware.at->bytes;
#endif
	hardware.at = NULL;
	smlm_i2c_report(&bus, error, hardware.now);
}

/* ----------------------------------------------------- as a case plays it */

/* What it cannot send has replied, by a handler that ran since the start. */
static bool
at_work(smlm_i2c_wire_t *wire)
{
	if (hardware.at != NULL && !sends_address_alone &&
	    hardware.wire.count == 0 && hardware.wire.wanted == 0)
		report(0);
	*wire = hardware.wire;
	return (hardware.at != NULL);
}

static void
finish(smlm_i2c_end_t how, const uint8_t *arrived, uint32_t count)
{
	if (hardware.at == NULL || count > hardware.wire.wanted)
		abort();
	memcpy(hardware.at->bytes, arrived, count);
#ifdef TEST_I2C_SEED_BEHIND_THE_ROOM
	/* Seeded fault: a byte more than the room has. */
	if (count == hardware.at->size)
		hardware.at->bytes[count] = 0;
#endif
#ifdef TEST_I2C_SEED_SHORT_REPLY
	/* Seeded fault: what broke off behind a byte is told as whole. */
	if (count > 0)
		how = I2C_REPLIES;
#endif
	if (how == I2C_REPLIES)
		report(0);
	else
		report(how == I2C_BREAKS_OFF ? SMLM_I2C_FAILED :
		    SMLM_I2C_NO_ANSWER);
}

static void
let_pass(smlm_i2c_wait_t much)
{
	hardware.now += much == I2C_A_TURN ? TURN : ROUND;
	if (hardware.alarm <= hardware.now)
		smlm_bus_expired(&bus, hardware.now);
}

static void
settle(void)
{
	if (hardware.at != NULL && hardware.aborting)
		report(SMLM_I2C_FAILED);
}

static void
configure(void *state, smlm_ready_t *flag, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	static uint32_t clock;

	(void)state;
	(void)strings;
	(void)end;
	smlm_i2c_configure(storage, room, &bus, &clock, flag, parameters);
}

/* --------------------------------------------------------- the generated fake */

/*
 * A part behind the fake: the driver answers first, and the fake is handed that
 * as the next step of its script, so what a case sees is the fake's.
 */
typedef struct {
	smlm_fake_t		fake;
	smlm_fake_answer_t	step;
	smlm_bus_client_t	client;		/* and its room */
} faked_t;

/* The openings, closes and discards of every fake that no script foresaw. */
static uint32_t strays;

static uint64_t
open_faked(uint32_t operation, faked_t *part, uint32_t first, uint32_t second,
    uint32_t third, smlm_lent_t *lent)
{
	part->step = (smlm_fake_answer_t){ .operation = operation };
	part->step.words = smlm_i2c_scopes[operation].open(&part->client, first,
	    second, third, &part->step.lent);
	part->fake.script = &part->step;
	part->fake.steps = 1;
	part->fake.taken = 0;
	return (smlm_kinds_fakescopes_I2c_device[operation].open(&part->fake,
	    first, second, third, lent));
}

static uint64_t
open_answer(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	return (open_faked(SMLM_KINDS_OPERATION_I2c_device_answer, state,
	    first, second, third, lent));
}

static uint64_t
open_exchange(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	return (open_faked(SMLM_KINDS_OPERATION_I2c_device_exchange, state,
	    first, second, third, lent));
}

static void
close_answer(void *state, uint32_t count)
{
	enum { ANSWER = SMLM_KINDS_OPERATION_I2c_device_answer };
	faked_t *part = state;

	smlm_kinds_fakescopes_I2c_device[ANSWER].close(&part->fake, count);
	smlm_i2c_scopes[ANSWER].close(&part->client, count);
}

static void
close_exchange(void *state, uint32_t count)
{
	enum { EXCHANGE = SMLM_KINDS_OPERATION_I2c_device_exchange };
	faked_t *part = state;

	smlm_kinds_fakescopes_I2c_device[EXCHANGE].close(&part->fake, count);
	smlm_i2c_scopes[EXCHANGE].close(&part->client, count);
}

static void
discard_exchange(void *state)
{
	enum { EXCHANGE = SMLM_KINDS_OPERATION_I2c_device_exchange };
	faked_t *part = state;

	smlm_kinds_fakescopes_I2c_device[EXCHANGE].discard(&part->fake);
	smlm_i2c_scopes[EXCHANGE].discard(&part->client);
}

static void
reset_faked(void *state, uint32_t end)
{
	faked_t *part = state;

	(void)end;
	strays += part->fake.strays;
	part->fake.strays = 0;
	smlm_fake_reset(&part->fake, 1);
	smlm_bus_reset(&part->client, 1);
}

static void
configure_faked(void *state, smlm_ready_t *flag, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	faked_t *part = storage;

	smlm_fake_configure(&part->fake, NULL, NULL, parameters, strings, end);
	configure(state, flag, &part->client, parameters, strings, end);
}

static smlm_kinds_scopes_I2c_device_t faked_scopes = {
	[SMLM_KINDS_OPERATION_I2c_device_answer] = { .open = open_answer,
	    .close = close_answer },
	[SMLM_KINDS_OPERATION_I2c_device_exchange] = { .open = open_exchange,
	    .close = close_exchange, .discard = discard_exchange } };

/* --------------------------------------------------------------- the tests */

static const smlm_range_t every_part[] =
    SMLM_I2C_ADMITS(SMLM_KINDS_LEAST_I2c_device_address,
    SMLM_KINDS_GREATEST_I2c_device_address);

/* An entry of a board's table without its rooms: the bus, a place for each part. */
#define	ENTRY(its_bytes, its_scopes, its_reset, its_configure)		\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device],	\
	    .calls = smlm_i2c_calls, .scopes = (its_scopes),		\
	    .reset = (its_reset), .configure = (its_configure),		\
	    .ready = ready, .name = "I2C0",				\
	    .admits = every_part, .range_counts = smlm_i2c_both_speeds,	\
	    .ends = smlm_i2c_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_I2c_device,			\
	    .places = I2C_PARTS,					\
	    .storage = { .fixed = (its_bytes) } }

static const smlm_device_t driven = ENTRY(sizeof(smlm_bus_client_t),
    smlm_i2c_scopes, smlm_bus_reset, configure);
static const smlm_device_t scripted = ENTRY(sizeof(faked_t), faked_scopes,
    reset_faked, configure_faked);

/* The bus that a run of cases is over. */
static smlm_i2c_t under_test;

static void
renew(void)
{
	smlm_device_t entry = *under_test.device;

	smlm_i2c_engine_give_up();
	settle();
	if (!smlm_bus_quiet(&bus))
		exit(EXIT_FAILURE);
	memset(&hardware, 0, sizeof(hardware));
	hardware.alarm = SMLM_NEVER;
	room = under_test.room;
	entry.storage.fixed += room;
	smlm_i2c_engine_begin(&entry, 1, under_test.addresses, smlm_i2c_slow);
}

/* Runs the cases with small, odd and large room, the random one by seeds. */
static void
run_cases(smlm_unit_t *unit, const smlm_device_t *device)
{
	static const uint32_t rooms[] = { I2C_ROOM_LEAST, 13, I2C_ROOM_MOST };

	for (uint32_t i = 0; i < COUNT(rooms) * SMLM_I2C_CASES; i++) {
		const smlm_i2c_case_t *c = &smlm_i2c_cases[i % SMLM_I2C_CASES];

		under_test = (smlm_i2c_t){ .device = device,
		    .parts = smlm_i2c_parts[0],
		    .room = rooms[i / SMLM_I2C_CASES],
		    .addresses = { 0x48, 0x19 }, .renew = renew,
		    .at_work = at_work, .finish = finish, .wait = let_pass,
		    .settle = settle };
		for (uint32_t seed = 1; seed <= 20; seed++) {
			uint32_t line;

			sends_address_alone = seed % 2 == 0;
			line = c->run(&under_test, seed);
			if (line != 0)
				smlm_unit_fail(unit, "i2c_cases.c", (int)line,
				    c->name);
			SMLM_CHECK_EQ(unit, line, 0);
			renew();
			SMLM_CHECK_EQ(unit, strays, 0);
		}
	}
}

static void
test_driver(smlm_unit_t *unit)
{
	run_cases(unit, &driven);
}

static void
test_fake(smlm_unit_t *unit)
{
	run_cases(unit, &scripted);
}

/* The arenas of the last engines are looked at too. */
static void
test_left(smlm_unit_t *unit)
{
	(void)unit;
	renew();
	renew();
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_driver),
	SMLM_UNIT_CASE(test_fake),
	SMLM_UNIT_CASE(test_left),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
