/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C buses of a board under Zephyr, from the state of an entry to a chip's
 * controller, over a model of that: the cases of every I2C driver on each of the two
 * buses, and what this one has of its own, a line that a part holds, a stop that does
 * not come or comes early, and two buses that know nothing of each other.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "host_waits.h"
#include "i2c_buses.h"
#include "i2c_cases.h"
#include "i2c_engine.h"
#include "i2c_model.h"
#include "smlm_zephyr.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	/* In ticks: 50 ms and 1 ms rounded up, and one for the tick that has begun. */
	TURN = I2C_MODEL_TICKS(50000) + 1,
	STOP = I2C_MODEL_TICKS(1000) + 1,
	RECOVERY = I2C_MODEL_TICKS(3100),
	A_REST = I2C_MODEL_TICKS(91000),
	EXCHANGE = SMLM_KINDS_OPERATION_I2c_device_exchange,
	ANSWER = SMLM_KINDS_OPERATION_I2c_device_answer,
	BUSY = SMLM_KINDS_ERROR_I2c_device_exchange_Busy,
	EMPTY = SMLM_KINDS_ERROR_I2c_device_answer_Empty,
	NO_ANSWER = SMLM_KINDS_ERROR_I2c_device_answer_NoAnswer,
	TIMEOUT = SMLM_KINDS_ERROR_I2c_device_answer_Timeout,
	UNAVAILABLE = SMLM_KINDS_ERROR_I2c_device_answer_Unavailable,
	WRONG = 99
};

#define	BUSES(ROW)							\
	ROW(FIRST, "I2C0", 0, 16, 8, SMLM_KINDS_LEAST_I2c_device_address, \
	    SMLM_KINDS_GREATEST_I2c_device_address, smlm_i2c_both_speeds) \
	ROW(SECOND, "I2C1", 1, 32, 26, SMLM_KINDS_LEAST_I2c_device_address, \
	    SMLM_KINDS_GREATEST_I2c_device_address, smlm_i2c_both_speeds)

enum { BUSES(SMLM_ZEPHYR_I2C_NUMBER) };

static const smlm_device_t devices[] = { BUSES(SMLM_ZEPHYR_I2C_ENTRY) };

static const uint32_t addresses[I2C_PARTS] = { 0x48, 0x19 };

/* The client of a part, which its storage begins with. */
static smlm_bus_client_t *
client_of(uint32_t bus, uint32_t part)
{
	return (smlm_i2c_parts[bus][part]);
}

/* The bytes of every reply that a test of its own plays. */
static const uint8_t reply[SMLM_ZEPHYR_I2C_ROOM] = { 200, 199, 198, 197, 196, 195 };

/* The bus that the cases are run on, and whether an abandoned transfer stops. */
static uint32_t tested;
static bool stop_comes;

static bool
running(uint32_t bus)
{
	smlm_i2c_wire_t seen;

	return (i2c_model_at_work(bus, &seen));
}

/* The host that waits for the quiet of what the last test left at work. */
static smlm_host_waits_t host = { .quiet = smlm_zephyr_i2c_quiet };

static void
rung(void)
{
	(void)smlm_host_reads(&host);
}

static void
renew_at(const uint32_t speeds[I2C_PARTS])
{
	/* What the last test left is given up, and ends first. */
	smlm_i2c_engine_give_up();
	i2c_model_rung = rung;
	(void)smlm_host_reads(&host);
	i2c_model_pass(i2c_model_now() + 3 * STOP);
	smlm_host_has_to_know(&host);
	smlm_zephyr_i2c_quiesce();
	i2c_model_reset();
	smlm_i2c_engine_begin(devices, SMLM_ZEPHYR_I2C_BUSES, addresses, speeds);
}

static void
renew(void)
{
	renew_at(smlm_i2c_slow);
}

/* ----------------------------------------------- the cases of every I2C driver */

static bool
at_work(smlm_i2c_wire_t *seen)
{
	return (i2c_model_at_work(tested, seen));
}

static void
finish(smlm_i2c_end_t how, const uint8_t *bytes, uint32_t count)
{
	if (how == I2C_REPLIES)
		i2c_model_whole(tested, bytes);
	else
		i2c_model_break(tested, how, bytes,
		    how == I2C_BREAKS_OFF ? count : 0);
}

static void
let_pass(smlm_i2c_wait_t much)
{
	if (much == I2C_A_RECOVERY) {
		i2c_model_pass(i2c_model_now() + RECOVERY);
		return;
	}
	i2c_model_leap(i2c_model_now() + (much == I2C_A_TURN ? TURN :
	    SMLM_ZEPHYR_I2C_PARTS * (TURN + STOP)));
}

static void
settle(void)
{
	/* One that was asked to stop has no more than a stop's time. */
	if (!running(tested) || !i2c_model_is_due_in(tested, STOP))
		return;
	if (stop_comes)
		i2c_model_stop(tested, reply, 0);
	else
		i2c_model_leap(i2c_model_now() + STOP);
}

static void
hold_data(void)
{
	wires[tested].data_held = 4;
}

static void
test_cases(smlm_unit_t *unit)
{
	for (tested = 0; tested < SMLM_ZEPHYR_I2C_BUSES; tested++) {
		const smlm_i2c_t under_test = { .device = &devices[tested],
			.parts = smlm_i2c_parts[tested],
			.room = SMLM_ZEPHYR_I2C_ROOM, .addresses = { 0x48, 0x19 },
			.renew = renew, .at_work = at_work, .finish = finish,
			.wait = let_pass, .settle = settle,
			.hold_data = hold_data };

		renew();
		for (uint32_t i = 0; i < SMLM_I2C_CASES * 20; i++) {
			const smlm_i2c_case_t *const c = &smlm_i2c_cases[i / 20];
			const uint32_t seed = i % 20 + 1;
			uint32_t line;

			stop_comes = seed % 2 == 0;
			line = c->run(&under_test, seed);
			if (line != 0)
				smlm_unit_fail(unit, "i2c_cases.c", (int)line,
				    c->name);
			SMLM_CHECK_EQ(unit, line, 0);
			renew();
		}
	}
}

/* --------------------------------------------------- this controller's own */

static uint32_t
start(uint32_t bus, uint32_t part, uint32_t count, uint32_t wanted)
{
	smlm_bus_client_t *const state = client_of(bus, part);
	smlm_lent_t lent;
	const uint64_t refused = smlm_i2c_scopes[EXCHANGE].open(state, wanted, 0, 0,
	    &lent);

	if (refused != 0)
		return ((uint32_t)refused);
	memset(lent.room, 7, count);
	smlm_i2c_scopes[EXCHANGE].close(state, count);
	return (0);
}

/* The part's answer, WRONG for a reply of other bytes than the test's. */
static uint32_t
answer(uint32_t bus, uint32_t part, uint32_t wanted)
{
	smlm_bus_client_t *const state = client_of(bus, part);
	smlm_lent_t lent;
	uint32_t found = (uint32_t)smlm_i2c_scopes[ANSWER].open(state, 0, 0, 0,
	    &lent);

	if (found != 0)
		return (found);
	if (lent.length != wanted || memcmp(lent.bytes, reply, wanted) != 0)
		found = WRONG;
	smlm_i2c_scopes[ANSWER].close(state, 0);
	return (found);
}

/*
 * Transfers of either way and of both follow one another, so the controller's count of
 * a way that one has not is another's.
 */
static void
test_ways(smlm_unit_t *unit)
{
	static const struct { uint32_t count, wanted; } ways[] = {
		{ 3, 5 }, { 0, 6 }, { 2, 0 }, { 0, 1 }, { 1, 6 },
		{ SMLM_ZEPHYR_I2C_ROOM, 0 },
		{ SMLM_ZEPHYR_I2C_ROOM, SMLM_ZEPHYR_I2C_ROOM } };

	renew();
	for (uint32_t i = 0; i < COUNT(ways); i++) {
		SMLM_CHECK_EQ(unit, start(0, 0, ways[i].count, ways[i].wanted), 0);
		i2c_model_whole(0, reply);
		SMLM_CHECK_EQ(unit, answer(0, 0, ways[i].wanted), 0);
	}
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
}

/* Every exchange has the clock of its bus's slowest part, and never a faster one. */
static void
test_clock(smlm_unit_t *unit)
{
	for (uint32_t of = 0; of < SMLM_I2C_CLOCKS * I2C_PARTS; of++) {
		const smlm_i2c_clock_t *const c = &smlm_i2c_clocks[of / I2C_PARTS];
		const uint32_t part = of % I2C_PARTS;

		renew_at(c->speeds);
		for (uint32_t bus = 0; bus < SMLM_ZEPHYR_I2C_BUSES; bus++) {
			SMLM_CHECK_EQ(unit, start(bus, part, 1, 1), 0);
			SMLM_CHECK(unit, i2c_model_clock(bus) <= c->clock &&
			    i2c_model_clock(bus) > c->clock / 10 * 9);
			i2c_model_whole(bus, reply);
			SMLM_CHECK_EQ(unit, answer(bus, part, 1), 0);
		}
	}
}

/* A stop that nobody asked for, before every byte is through, is no reply. */
static void
test_early_stop(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 6), 0);
	i2c_model_stop(0, reply, 5);
	SMLM_CHECK_EQ(unit, answer(0, 0, 6), UNAVAILABLE);
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
}

/*
 * A part that holds the data line is clocked until it lets go, at most nine times for
 * each exchange: the one that met it runs then, unless its holder has ended meanwhile,
 * and fails where the line did not come free.
 */
static void
test_data_held(smlm_unit_t *unit)
{
	for (uint32_t clocks = 1; clocks <= 20; clocks++) {
		const bool gone = clocks % 3 == 0;
		const bool runs = clocks <= 9 && !gone, next_runs = clocks <= 18;

		renew();
		wires[0].data_held = clocks;
		SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
		SMLM_CHECK_EQ(unit, start(0, 1, 1, 1), 0);
		SMLM_CHECK(unit, !smlm_zephyr_i2c_quiet());
		if (gone)
			smlm_bus_reset(client_of(0, 0), 1);
		i2c_model_pass(i2c_model_now() + 2 * RECOVERY);
		SMLM_CHECK_EQ(unit, wires[0].clocks, clocks < 18 ? clocks : 18);
		SMLM_CHECK(unit, smlm_zephyr_i2c_clock_high(0));
		SMLM_CHECK_EQ(unit, running(0), next_runs);
		SMLM_CHECK_EQ(unit, answer(0, 0, 1),
		    gone || runs ? EMPTY : UNAVAILABLE);
		for (uint32_t left = runs + next_runs; left > 0; left--)
			i2c_model_whole(0, reply);
		SMLM_CHECK_EQ(unit, wires[0].begins, runs + next_runs);
		SMLM_CHECK_EQ(unit, answer(0, 0, 1), runs ? 0 : EMPTY);
		SMLM_CHECK_EQ(unit, answer(0, 1, 1), next_runs ? 0 : UNAVAILABLE);
		SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
	}
}

/*
 * While a held line is freed, its holder ends at any time and its exchange never
 * begins, an interrupt that nobody asked for is no report, and an exchange whose time
 * passed before a late handler does not begin.
 */
static void
test_data_held_meanwhile(smlm_unit_t *unit)
{
	uint32_t ends = 0;

	for (;; ends++) {
		renew();
		wires[0].data_held = 4;
		SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
		i2c_model_pass(ends);
		if (running(0) || ends > RECOVERY)
			break;
		i2c_model_stray(0);
		SMLM_CHECK_EQ(unit, answer(0, 0, 1), EMPTY);
		smlm_bus_reset(client_of(0, 0), 1);
		SMLM_CHECK_EQ(unit, start(0, 1, 1, 1), 0);
		i2c_model_pass(ends + RECOVERY);
		SMLM_CHECK_EQ(unit, wires[0].begins, 1);
		i2c_model_whole(0, reply);
		SMLM_CHECK_EQ(unit, answer(0, 1, 1), 0);
	}
	SMLM_CHECK(unit, ends > 4 && ends <= RECOVERY);

	for (uint32_t late = 0; late < ends; late++) {
		renew();
		wires[0].data_held = 4;
		SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
		i2c_model_pass(late);
		i2c_model_leap(late + TURN);
		SMLM_CHECK_EQ(unit, answer(0, 0, 1), TIMEOUT);
		i2c_model_pass(late + TURN + RECOVERY);
		SMLM_CHECK_EQ(unit, wires[0].begins, 0);
		SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
	}
}

/*
 * Behind a line that came free, an exchange of nothing has its answer without a
 * transfer, and one whose clock is low by then fails.
 */
static void
test_data_freed_for_nothing(smlm_unit_t *unit)
{
	smlm_lent_t lent;

	renew();
	wires[0].data_held = 4;
	SMLM_CHECK_EQ(unit, start(0, 0, 0, 0), 0);
	i2c_model_pass(RECOVERY);
	SMLM_CHECK_EQ(unit, answer(0, 0, 0), 0);
	/* An interrupt that nobody asked for begins nothing in room that is lent. */
	SMLM_CHECK_EQ(unit, (uint32_t)smlm_i2c_scopes[EXCHANGE].open(
	    client_of(0, 0), 4, 0, 0, &lent), 0);
	i2c_model_stray(0);
	SMLM_CHECK_EQ(unit, wires[0].begins, 0);
	smlm_i2c_scopes[EXCHANGE].discard(client_of(0, 0));

	wires[0].data_held = 4;
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	wires[0].clock_held = true;
	i2c_model_pass(2 * RECOVERY);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), UNAVAILABLE);
	SMLM_CHECK_EQ(unit, wires[0].begins, 0);
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
}

/*
 * The kernel has told nothing of the time for a long while when a part is found to hold
 * the data line: the exchange has the time of its turn all the same.
 */
static void
test_data_held_after_a_rest(smlm_unit_t *unit)
{
	renew();
	i2c_model_pass(A_REST);
	wires[0].data_held = 9;
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	SMLM_CHECK_EQ(unit, start(0, 1, 1, 1), 0);
	i2c_model_pass(A_REST + I2C_MODEL_TICKS(1500));
	SMLM_CHECK_EQ(unit, wires[0].begins, 0);
	i2c_model_pass(A_REST + I2C_MODEL_TICKS(4200));
	SMLM_CHECK_EQ(unit, wires[0].begins, 1);
	i2c_model_pass(A_REST + TURN - 1);
	SMLM_CHECK(unit, running(0));
	for (uint32_t part = 0; part < I2C_PARTS; part++) {
		SMLM_CHECK_EQ(unit, answer(0, part, 1), EMPTY);
		i2c_model_whole(0, reply);
		SMLM_CHECK_EQ(unit, answer(0, part, 1), 0);
	}
}

/* Nothing frees a clock that is held: it is told at once, and nothing is tried. */
static void
test_clock_held(smlm_unit_t *unit)
{
	renew();
	wires[0].clock_held = true;
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), UNAVAILABLE);
	SMLM_CHECK_EQ(unit, wires[0].begins + wires[0].clocks, 0);
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
}

/*
 * A part that holds the clock in the middle of a transfer has the turn's bound, and the
 * controller is off the bus a millisecond later though no stop came: the bus never
 * waits for a part.
 */
static void
test_clock_held_midway(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	i2c_model_pass(TURN - 1);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), EMPTY);
	i2c_model_pass(TURN);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), TIMEOUT);
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), BUSY);
	SMLM_CHECK(unit, i2c_model_is_on(0));
	i2c_model_pass(TURN + STOP);
	SMLM_CHECK(unit, !i2c_model_is_on(0));
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	i2c_model_whole(0, reply);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), 0);
}

/*
 * A part refused its address, and holds the clock so that no stop comes: the program has
 * that answer a millisecond later, and the bus is free.
 */
static void
test_refused_without_a_stop(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	i2c_model_refuse(0);
	i2c_model_pass(STOP - 1);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), EMPTY);
	i2c_model_pass(STOP);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), NO_ANSWER);
	SMLM_CHECK(unit, !i2c_model_is_on(0));
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	i2c_model_whole(0, reply);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), 0);
}

/* A part of one bus that never lets go keeps nobody waiting on the other. */
static void
test_two_buses(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, start(0, 0, 1, 1), 0);
	SMLM_CHECK_EQ(unit, start(1, 0, 1, 1), 0);
	SMLM_CHECK_EQ(unit, start(1, 1, 1, 0), 0);
	i2c_model_whole(1, reply);
	i2c_model_break(1, I2C_NO_PART, reply, 0);
	SMLM_CHECK_EQ(unit, answer(1, 0, 1), 0);
	SMLM_CHECK_EQ(unit, answer(1, 1, 0), NO_ANSWER);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), EMPTY);
	SMLM_CHECK(unit, !smlm_zephyr_i2c_quiet());
	i2c_model_whole(0, reply);
	SMLM_CHECK_EQ(unit, answer(0, 0, 1), 0);
	SMLM_CHECK(unit, smlm_zephyr_i2c_quiet());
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
	SMLM_UNIT_CASE(test_cases),
	SMLM_UNIT_CASE(test_ways),
	SMLM_UNIT_CASE(test_clock),
	SMLM_UNIT_CASE(test_early_stop),
	SMLM_UNIT_CASE(test_data_held),
	SMLM_UNIT_CASE(test_data_held_meanwhile),
	SMLM_UNIT_CASE(test_data_freed_for_nothing),
	SMLM_UNIT_CASE(test_data_held_after_a_rest),
	SMLM_UNIT_CASE(test_clock_held),
	SMLM_UNIT_CASE(test_clock_held_midway),
	SMLM_UNIT_CASE(test_refused_without_a_stop),
	SMLM_UNIT_CASE(test_two_buses),
	SMLM_UNIT_CASE(test_left),
};

int
main(int argc, char *argv[])
{
	if (smlm_fake_init() != 0)
		return (EXIT_FAILURE);
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
