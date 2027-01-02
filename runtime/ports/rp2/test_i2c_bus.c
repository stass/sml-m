/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of the RP2040's I2C bus over a model of its hardware: the cases of
 * every I2C driver, and what this controller has of its own, its two queues, a line
 * that a part holds and the end of a transfer that nothing on the bus ends.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "host_waits.h"
#include "i2c_cases.h"
#include "i2c_engine.h"
#include "i2c_model.h"
#include "i2c_pads.h"
#include "unit.h"
#include "unit_turn.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum {
	DATA = 4,
	TURN = 50000,
	STOP = 1000,
	RECOVERY = 200,
	ANSWER = SMLM_KINDS_OPERATION_I2c_device_answer,
	EXCHANGE = SMLM_KINDS_OPERATION_I2c_device_exchange,
	BUSY = SMLM_KINDS_ERROR_I2c_device_exchange_Busy,
	EMPTY = SMLM_KINDS_ERROR_I2c_device_answer_Empty,
	TIMEOUT = SMLM_KINDS_ERROR_I2c_device_answer_Timeout,
	UNAVAILABLE = SMLM_KINDS_ERROR_I2c_device_answer_Unavailable,
	WRONG = 99
};

/* The bus under test, and the pairs that engines in turn have it on. */
#ifndef SMLM_RP2350B
#define	PAIRS(X)							\
	X(GP4, "GP4", 4) X(GP6, "GP6", 6) X(GP8, "GP8", 8)		\
	X(GP28, "GP28", 28)
#else
#define	PAIRS(X)							\
	X(GP4, "GP4", 4) X(GP6, "GP6", 6) X(GP8, "GP8", 8)		\
	X(GP28, "GP28", 28) X(GP30, "GP30", 30) X(GP32, "GP32", 32)	\
	X(GP46, "GP46", 46)
#endif
enum { SMLM_RP2_I2C_NUMBER(UNDER_TEST, "I2C", DATA) PAIRS(SMLM_RP2_I2C_NUMBER) };

static const smlm_device_t entry[] = {
	SMLM_RP2_I2C_ENTRY(UNDER_TEST, "I2C", DATA)
};
static const smlm_device_t pairs[] = { PAIRS(SMLM_RP2_I2C_ENTRY) };

/* The controller of each pair, by the chips' datasheets; the last three are the larger's. */
static const uint8_t controllers[] = { 0, 1, 0, 0, 1, 0, 1 };
static_assert(COUNT(controllers) >= COUNT(pairs), "a controller for each pair");

static const uint32_t addresses[I2C_PARTS] = { 0x48, 0x19 };

/* The client of a part, which its storage begins with. */
static smlm_bus_client_t *
client_of(uint32_t part)
{
	return (smlm_i2c_parts[0][part]);
}

/* What of the transfer has been on the wire. */
static struct {
	uint32_t	begun;		/* the number of that transfer */
	i2c_command_t	commands[2 * SMLM_RP2_I2C_ROOM];
	uint32_t	count;
	uint32_t	replied;
} wire;

/* The bytes sent so far go over the wire, but for the stop behind the last. */
static void
send(void)
{
	i2c_command_t *next;

	if (wire.begun != i2c_model.begins) {
		memset(&wire, 0, sizeof(wire));
		wire.begun = i2c_model.begins;
	}
	do
		next = &wire.commands[wire.count];
	while (i2c_model.running && !i2c_model.aborting &&
	    (wire.count == 0 || !next[-1].read) && i2c_model_command(next) &&
	    ++wire.count < COUNT(wire.commands));
}

/*
 * One more byte of the reply, whose command is on the wire already or comes now, but
 * where the driver handed on no more.
 */
static bool
reply(uint8_t byte)
{
	uint32_t asked = 0;

	for (uint32_t i = 0; i < wire.count; i++)
		asked += wire.commands[i].read;
	if (asked == wire.replied &&
	    !i2c_model_command(&wire.commands[wire.count]))
		return (false);
	wire.count += asked == wire.replied;
	wire.replied++;
	i2c_model_reply(byte);
	return (true);
}

static void
lose(i2c_loss_t loss)
{
	i2c_model_lose(loss);
	i2c_model_stop();
}

/* ----------------------------------------------- the cases of every I2C driver */

static bool stop_comes;

/* The host that waits for the quiet of what the last test left at work. */
static smlm_host_waits_t host = { .quiet = i2c_model_quiet };

static void
rung(void)
{
	(void)smlm_host_reads(&host);
}

/* What the last engine left is given up, and ends. */
static void
give_up(void)
{
	smlm_i2c_engine_give_up();
	i2c_model_rung = rung;
	(void)smlm_host_reads(&host);
	i2c_model_pass(i2c_model.now + 2 * STOP);
	smlm_host_has_to_know(&host);
	smlm_rp2_bus_ends();
}

static void
renew_at(const uint32_t speeds[I2C_PARTS])
{
	give_up();
	i2c_model_reset();
	memset(&wire, 0, sizeof(wire));
	smlm_i2c_engine_begin(entry, 1, addresses, speeds);
}

static void
renew(void)
{
	renew_at(smlm_i2c_slow);
}

static bool
at_work(smlm_i2c_wire_t *seen)
{
	send();
	*seen = (smlm_i2c_wire_t){ .address = i2c_model.address };
	if (!i2c_model.running)
		return (false);
	for (uint32_t part = 0; part < I2C_PARTS; part++)
		if (addresses[part] == i2c_model.address)
			seen->wanted = client_of(part)->wanted;
	for (uint32_t i = 0; i < wire.count; i++) {
		if (wire.commands[i].read)
			continue;
		if (i + 1 < wire.count)
			seen->stopped |= wire.commands[i].last;
		seen->bytes[seen->count++] = wire.commands[i].byte;
	}
	return (true);
}

static void
finish(smlm_i2c_end_t how, const uint8_t *bytes, uint32_t count)
{
	const bool abandoned = i2c_model.aborting;

	/*
	 * The end of an abandoned transfer came before the controller could stop it,
	 * with what was handed on by then.
	 */
	i2c_model.aborting = false;
	send();
	for (uint32_t i = 0; i < count; i++)
		if (!reply(bytes[i]) && !abandoned)
			exit(EXIT_FAILURE);
	if (how == I2C_REPLIES)
		i2c_model_stop();
	else
		lose(how == I2C_BREAKS_OFF ? I2C_MODEL_LOST :
		    I2C_MODEL_UNACKNOWLEDGED);
}

static void
let_pass(smlm_i2c_wait_t much)
{
	if (much == I2C_A_RECOVERY) {
		i2c_model_pass(i2c_model.now + RECOVERY);
		return;
	}
	i2c_model_leap(i2c_model.now + (much == I2C_A_TURN ? TURN :
	    SMLM_RP2_I2C_PARTS * (TURN + STOP)));
}

static void
settle(void)
{
	if (!i2c_model.running || !i2c_model.aborting)
		return;
	/* The stop is seen before the controller says that it gave up. */
	if (stop_comes)
		i2c_model_stop();
	else
		i2c_model_leap(i2c_model.now + STOP);
}

static void
hold_data(void)
{
	i2c_model.data_held = true;
	i2c_model.data_clocks = 4;
}

static const smlm_i2c_t under_test = { .device = entry,
	.parts = smlm_i2c_parts[0],
	.room = SMLM_RP2_I2C_ROOM, .addresses = { 0x48, 0x19 },
	.renew = renew, .at_work = at_work, .finish = finish, .wait = let_pass,
	.settle = settle, .hold_data = hold_data };

static void
test_cases(smlm_unit_t *unit)
{
	renew();
	for (uint32_t i = 0; i < SMLM_I2C_CASES; i++) {
		for (uint32_t seed = 1; seed <= 20; seed++) {
			const smlm_i2c_case_t *const c = &smlm_i2c_cases[i];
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
start(uint32_t part, uint32_t count, uint32_t wanted)
{
	smlm_bus_client_t *const state = client_of(part);
	smlm_lent_t lent;
	const uint64_t answer = smlm_i2c_scopes[EXCHANGE].open(state, wanted, 0, 0,
	    &lent);

	if (answer != 0)
		return ((uint32_t)answer);
	for (uint32_t i = 0; i < count; i++)
		((uint8_t *)lent.room)[i] = (uint8_t)(i + 1);
	smlm_i2c_scopes[EXCHANGE].close(state, count);
	return (0);
}

/* The part's answer, WRONG for a reply of other bytes than the test's. */
static uint32_t
answer(uint32_t part, uint32_t wanted)
{
	smlm_bus_client_t *const state = client_of(part);
	smlm_lent_t lent;
	uint32_t found = (uint32_t)smlm_i2c_scopes[ANSWER].open(state, 0, 0, 0,
	    &lent);

	if (found != 0)
		return (found);
	if (lent.length != wanted)
		found = WRONG;
	for (uint32_t i = 0; i < wanted; i++)
		if (((const uint8_t *)lent.bytes)[i] != (uint8_t)(200 - i))
			found = WRONG;
	smlm_i2c_scopes[ANSWER].close(state, 0);
	return (found);
}

/*
 * Every length each way arrives whole through the two queues, with one restart, in
 * front of the first byte that is read behind one that is sent, and one stop.  The
 * handler runs once for a transfer that fits the queues but for each half queue of a
 * reply, and not once for each byte in any.
 */
static void
test_queues(smlm_unit_t *unit)
{
	enum { ROOM = SMLM_RP2_I2C_ROOM };

	renew();
	for (uint32_t of = 1; of < (ROOM + 1) * (ROOM + 1); of++) {
		const uint32_t count = of / (ROOM + 1), wanted = of % (ROOM + 1);
		const uint32_t before = i2c_model.interrupts;
		uint32_t runs;

		SMLM_CHECK_EQ(unit, start(0, count, wanted), 0);
		send();
		for (uint32_t i = 0; i < wanted; i++)
			reply((uint8_t)(200 - i));
		i2c_model_stop();
		runs = i2c_model.interrupts - before;
		SMLM_CHECK_EQ(unit, wire.count, count + wanted);
		for (uint32_t i = 0; i < wire.count; i++) {
			SMLM_CHECK_EQ(unit, wire.commands[i].read, i >= count);
			SMLM_CHECK_EQ(unit, wire.commands[i].last,
			    i + 1 == wire.count);
			SMLM_CHECK_EQ(unit, wire.commands[i].restart,
			    i == count && i > 0);
			if (i < count)
				SMLM_CHECK_EQ(unit, wire.commands[i].byte, i + 1);
		}
		/* One begins the transfer, and one ends it. */
		SMLM_CHECK(unit, runs <= 2 + wanted / (I2C_BLOCK_DEPTH / 2) +
		    (count + wanted) / (I2C_BLOCK_DEPTH / 2));
		if (count + wanted <= I2C_BLOCK_DEPTH)
			SMLM_CHECK(unit, runs <= 2 + wanted /
			    (I2C_BLOCK_DEPTH / 2));
		SMLM_CHECK_EQ(unit, answer(0, wanted), 0);
	}
	SMLM_CHECK(unit, i2c_model_quiet());
}

/* Every exchange has the clock of the slowest part, whichever part it is with. */
static void
test_clock(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < SMLM_I2C_CLOCKS; i++) {
		renew_at(smlm_i2c_clocks[i].speeds);
		for (uint32_t part = 0; part < I2C_PARTS; part++) {
			SMLM_CHECK_EQ(unit, start(part, 1, 1), 0);
			SMLM_CHECK_EQ(unit, i2c_model.hz, smlm_i2c_clocks[i].clock);
			send();
			reply(200);
			i2c_model_stop();
			SMLM_CHECK_EQ(unit, answer(part, 1), 0);
		}
	}
}

/* A speed between the two is no speed of the chip's. */
static void
test_speeds_refused(smlm_unit_t *unit)
{
	static const uint32_t between[I2C_PARTS] = { SMLM_I2C_SLOW, 250000 };

	renew();
	smlm_i2c_engine_give_up();
	SMLM_CHECK(unit, smlm_i2c_engine_refuses(entry, 1, addresses, between));
}

/*
 * A handler that comes late loses nothing, whatever moment it is late at: the wire
 * goes on for as long as there are commands, one of them on the wire while the
 * handler hands on more, and what they bring back has room.
 */
static void
test_late_handler(smlm_unit_t *unit)
{
	enum { WANTED = SMLM_RP2_I2C_ROOM };

	renew();
	for (uint32_t first = 1; first <= I2C_BLOCK_DEPTH; first++) {
		uint32_t arrived = 0, stretch = first;

		SMLM_CHECK_EQ(unit, start(0, 1, WANTED), 0);
		send();
		while (arrived < WANTED) {
			const uint32_t before = save_and_disable_interrupts();
			const uint32_t end = arrived + stretch;
			bool more = true;

			while (more && arrived < end && arrived < WANTED) {
				i2c_model_reply((uint8_t)(200 - arrived++));
				more = i2c_model_command(&wire.commands[0]);
			}
			restore_interrupts(before);
			if (!more && arrived < WANTED)
				SMLM_CHECK(unit,
				    i2c_model_command(&wire.commands[0]));
			stretch = WANTED;
		}
		i2c_model_stop();
		SMLM_CHECK_EQ(unit, answer(0, WANTED), 0);
	}
}

/* A stop of another controller, before ours is at its transfer, ends nothing. */
static void
test_stop_of_another(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	i2c_model_stop();
	SMLM_CHECK_EQ(unit, answer(0, 1), EMPTY);
	send();
	reply(200);
	i2c_model_stop();
	SMLM_CHECK_EQ(unit, answer(0, 1), 0);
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
		i2c_model.data_held = true;
		i2c_model.data_clocks = clocks;
		SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
		SMLM_CHECK_EQ(unit, start(1, 1, 1), 0);
		if (gone)
			smlm_bus_reset(client_of(0), 1);
		i2c_model_pass(i2c_model.now + 2 * RECOVERY);
		SMLM_CHECK_EQ(unit, i2c_model.clocks, clocks < 18 ? clocks : 18);
		SMLM_CHECK_EQ(unit, i2c_block_high(DATA, I2C_CLOCK), true);
		SMLM_CHECK_EQ(unit, i2c_model.running, next_runs);
		SMLM_CHECK_EQ(unit, answer(0, 1),
		    gone || runs ? EMPTY : UNAVAILABLE);
		for (uint32_t left = runs + next_runs; left > 0; left--) {
			send();
			reply(200);
			i2c_model_stop();
		}
		SMLM_CHECK_EQ(unit, i2c_model.begins, runs + next_runs);
		SMLM_CHECK_EQ(unit, answer(0, 1), runs ? 0 : EMPTY);
		SMLM_CHECK_EQ(unit, answer(1, 1), next_runs ? 0 : UNAVAILABLE);
		SMLM_CHECK(unit, i2c_model_quiet());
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
		hold_data();
		SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
		i2c_model_pass(ends);
		if (i2c_model.running || ends > RECOVERY)
			break;
		i2c_block_pend(DATA);
		SMLM_CHECK_EQ(unit, answer(0, 1), EMPTY);
		smlm_bus_reset(client_of(0), 1);
		SMLM_CHECK_EQ(unit, start(1, 1, 1), 0);
		i2c_model_pass(ends + RECOVERY);
		SMLM_CHECK_EQ(unit, i2c_model.begins, 1);
		send();
		reply(200);
		i2c_model_stop();
		SMLM_CHECK_EQ(unit, answer(1, 1), 0);
	}
	SMLM_CHECK(unit, ends > 4 && ends <= RECOVERY);

	for (uint32_t late = 0; late < ends; late++) {
		renew();
		hold_data();
		SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
		i2c_model_pass(late);
		i2c_model_leap(1 + late + TURN);
		SMLM_CHECK_EQ(unit, answer(0, 1), TIMEOUT);
		i2c_model_pass(1 + late + TURN + RECOVERY);
		SMLM_CHECK_EQ(unit, i2c_model.begins, 0);
		SMLM_CHECK(unit, i2c_model_quiet());
	}
}

/*
 * Behind a line that came free, an exchange of nothing has its answer without a
 * transfer, and one whose clock is low by then fails.
 */
static void
test_data_freed_for_nothing(smlm_unit_t *unit)
{
	renew();
	hold_data();
	SMLM_CHECK_EQ(unit, start(0, 0, 0), 0);
	i2c_model_pass(RECOVERY);
	SMLM_CHECK_EQ(unit, answer(0, 0), 0);

	hold_data();
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	i2c_model.clock_held = true;
	i2c_model_pass(3 * RECOVERY);
	SMLM_CHECK_EQ(unit, answer(0, 1), UNAVAILABLE);
	SMLM_CHECK_EQ(unit, i2c_model.begins, 0);
	SMLM_CHECK(unit, i2c_model_quiet());
}

/*
 * For an erase of the flash no handler runs, for longer than a part may take to answer:
 * that time is none of the part's, so the exchange at the wire and the one behind it are
 * as without it, and a part that then says nothing has its own time and no more.
 */
static void
test_flash_erased_meanwhile(smlm_unit_t *unit)
{
	enum { ERASE = 400000 };

	for (uint32_t before = 0; before < TURN; before += TURN / 5) {
		for (uint32_t answers = 0; answers <= 1; answers++) {
			renew();
			SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
			SMLM_CHECK_EQ(unit, start(1, 1, 1), 0);
			send();
			i2c_model_pass(1 + before);
			smlm_rp2_held_us += ERASE;
			i2c_model_leap(i2c_model.now + ERASE);
			i2c_model_pass(ERASE + TURN);
			SMLM_CHECK_EQ(unit, answer(0, 1), EMPTY);
			if (answers == 0) {
				i2c_model_pass(1 + ERASE + TURN);
				SMLM_CHECK_EQ(unit, answer(0, 1), TIMEOUT);
				i2c_model_stop();
			} else {
				reply(200);
				i2c_model_stop();
				SMLM_CHECK_EQ(unit, answer(0, 1), 0);
			}
			send();
			reply(200);
			i2c_model_stop();
			SMLM_CHECK_EQ(unit, answer(1, 1), 0);
			SMLM_CHECK(unit, i2c_model_quiet());
		}
	}
}

/* Nothing frees a clock that is held: it is told at once, and nothing is tried. */
static void
test_clock_held(smlm_unit_t *unit)
{
	renew();
	i2c_model.clock_held = true;
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	SMLM_CHECK_EQ(unit, answer(0, 1), UNAVAILABLE);
	SMLM_CHECK_EQ(unit, i2c_model.begins + i2c_model.clocks, 0);
	SMLM_CHECK(unit, i2c_model_quiet());
}

/* The end of a transfer may come at any moment of the handler that runs. */
static void
test_end_in_the_handler(smlm_unit_t *unit)
{
	enum { WANTED = I2C_BLOCK_DEPTH / 2 + 1 };

	renew();
	SMLM_CHECK_EQ(unit, start(0, 0, WANTED), 0);
	send();
	i2c_model_end_late(200 - (WANTED - 1));
	for (uint32_t i = 0; i < WANTED - 1; i++)
		reply((uint8_t)(200 - i));
	SMLM_CHECK_EQ(unit, answer(0, WANTED), 0);
	SMLM_CHECK(unit, i2c_model_quiet());
}

/*
 * An abort while bytes still wait for room: none of them follows, and the stop ends
 * the transfer though the controller has not said yet that it gave up.
 */
static void
test_stop_before_the_abort(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, start(0, SMLM_RP2_I2C_ROOM, 0), 0);
	smlm_bus_reset(client_of(0), 1);
	SMLM_CHECK(unit, !i2c_model_quiet());
	i2c_model_stop();
	SMLM_CHECK(unit, i2c_model_quiet());
}

/*
 * A part that holds the clock in the middle of a transfer has the turn's bound, and
 * the controller is off the bus a millisecond later though no stop came: the bus
 * never waits for a part.
 */
static void
test_clock_held_midway(smlm_unit_t *unit)
{
	uint64_t began;

	renew();
	began = i2c_model.now;
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	send();
	i2c_model_pass(began + TURN - 1);
	SMLM_CHECK_EQ(unit, answer(0, 1), EMPTY);
	i2c_model_pass(began + TURN);
	SMLM_CHECK_EQ(unit, answer(0, 1), TIMEOUT);
	SMLM_CHECK_EQ(unit, start(0, 1, 1), BUSY);
	i2c_model_pass(began + TURN + STOP);
	SMLM_CHECK(unit, i2c_model_quiet());
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	send();
	reply(200);
	i2c_model_stop();
	SMLM_CHECK_EQ(unit, answer(0, 1), 0);
}

/* A pad that a device of another kind has beside the engines in turn. */
enum { ANOTHERS = 12 };

/*
 * From pads that no bus has, an engine has an exchange on one pair and is given up, and
 * the next begins one on another pair, whose bytes are on the wire.
 */
static void
in_turn(smlm_unit_t *unit, const smlm_device_t *first, const smlm_device_t *next)
{
	renew();
	give_up();
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		i2c_model_users[pad] = I2C_MODEL_NOBODY;
	i2c_model_users[ANOTHERS] = I2C_MODEL_ANOTHER;
	smlm_i2c_engine_begin(first, 1, addresses, smlm_i2c_slow);
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	send();
	reply(200);
	i2c_model_stop();
	SMLM_CHECK_EQ(unit, answer(0, 1), 0);
	give_up();
	smlm_i2c_engine_begin(next, 1, addresses, smlm_i2c_slow);
	SMLM_CHECK_EQ(unit, start(0, 1, 1), 0);
	send();
}

static uint32_t
data_of(const smlm_device_t *pair)
{
	return (((const smlm_rp2_i2c_pair_t *)pair->state)->data);
}

/*
 * What the next engine sends appears on its own pair and on no other pad.  A pair of the
 * other controller stays as it was left, and so does a pad that another device has.
 */
static void
test_send_in_turn(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(pairs) * COUNT(pairs); i++) {
		const uint32_t first = i / COUNT(pairs), next = i % COUNT(pairs);
		const bool stays = first == next ||
		    controllers[first] != controllers[next];

		in_turn(unit, &pairs[first], &pairs[next]);
		for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
			SMLM_CHECK_EQ(unit, i2c_model_reaches(pad),
			    pad / 2 == data_of(&pairs[next]) / 2);
		SMLM_CHECK_EQ(unit, i2c_block_given(data_of(&pairs[first])), stays);
		SMLM_CHECK_EQ(unit, i2c_block_given(data_of(&pairs[first]) + 1), stays);
		SMLM_CHECK_EQ(unit, i2c_model_users[ANOTHERS], I2C_MODEL_ANOTHER);
	}
}

/* The next engine reads what its part sends, whatever pair the one before had. */
static void
test_read_in_turn(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(pairs) * COUNT(pairs); i++) {
		in_turn(unit, &pairs[i / COUNT(pairs)], &pairs[i % COUNT(pairs)]);
		reply(200);
		i2c_model_stop();
		SMLM_CHECK_EQ(unit, answer(0, 1), 0);
	}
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
	SMLM_UNIT_CASE(test_queues),
	SMLM_UNIT_CASE(test_clock),
	SMLM_UNIT_CASE(test_speeds_refused),
	SMLM_UNIT_CASE(test_late_handler),
	SMLM_UNIT_CASE(test_stop_of_another),
	SMLM_UNIT_CASE(test_end_in_the_handler),
	SMLM_UNIT_CASE(test_stop_before_the_abort),
	SMLM_UNIT_CASE(test_data_held),
	SMLM_UNIT_CASE(test_data_held_meanwhile),
	SMLM_UNIT_CASE(test_data_freed_for_nothing),
	SMLM_UNIT_CASE(test_clock_held),
	SMLM_UNIT_CASE(test_clock_held_midway),
	SMLM_UNIT_CASE(test_send_in_turn),
	SMLM_UNIT_CASE(test_read_in_turn),
	SMLM_UNIT_CASE(test_left),
	SMLM_UNIT_CASE(test_flash_erased_meanwhile),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
