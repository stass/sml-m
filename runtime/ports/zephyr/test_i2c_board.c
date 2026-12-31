/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The bus of the board's own sensors, whose reader ends in the middle of a read: at every
 * step of the read its holder is canceled and its engine given up.  The port is to be quiet
 * soon and to say so, nothing writes the engine's memory from then on, and the next engine
 * finds a bus that works, whatever the sensor was left at.
 *
 * It needs nobody and nothing wired: it says what it finds as lines of text on the board's
 * console, a run behind another, and each run ends with a line that says whether it passed.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "i2c.h"
#include "i2c_buses.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "test_beacon.h"
#include "test_quiet.h"
#include "test_says.h"

enum {
	EXCHANGE = SMLM_KINDS_OPERATION_I2c_device_exchange,
	ANSWER = SMLM_KINDS_OPERATION_I2c_device_answer,
	EMPTY = SMLM_KINDS_ERROR_I2c_device_answer_Empty,
	CANCEL = SMLM_KINDS_END_I2c_device_cancel,
	SIDE = 64,		/* the bytes watched on each side of the place */
	HERTZ = 100000,		/* the one speed of the bus */
	WANTED = 24,		/* the bytes of the read that is cut off */
	/* That read by its bits, with its two addresses and its register, and more. */
	STEPS_US = 2900,
	TURNS = 200,
	QUIET_US = 30000,	/* the longest until the port is quiet */
	BEHIND_US = 10000,	/* many times what is left of the read */
	ANSWER_US = 1000000,

	/* The accelerometer's: the register of its name, and the bit that has it go on. */
	NAME = 0x0f,
	NAMED = 0x33,
	GO_ON = 0x80
};

/* The sensor's place as an arena has it, its room behind it, and what lies around it. */
static struct {
	uint8_t		before[SIDE];
	alignas(SMLM_ARENA_ALIGN) smlm_bus_client_t client;
	uint8_t		room[SMLM_ZEPHYR_I2C_ROOM];
	uint8_t		after[SIDE];
} place;

static uint32_t
us_since(uint64_t tick)
{
	return ((uint32_t)((smlm_zephyr_now() - tick) * 1000000 /
	    smlm_zephyr_tick_hz));
}

static void
wait_us(uint32_t us)
{
	const uint64_t began = smlm_zephyr_now();

	while (us_since(began) < us)
		;
}

/* The sensor for a new engine, on a port that is quiet. */
static void
configure(void)
{
	static const smlm_zephyr_i2c_bus_t bus = { .number = 0,
	    .data = SMLM_ZEPHYR_INTERNAL_DATA, .clock = SMLM_ZEPHYR_INTERNAL_CLOCK };
	const int64_t parameters[SMLM_KINDS_PARAMETERS_I2c_device] = {
		[SMLM_KINDS_PARAMETER_I2c_device_address] = SMLM_ZEPHYR_ACCELEROMETER,
		[SMLM_KINDS_PARAMETER_I2c_device_speed] = HERTZ };

	__builtin_memset(&place, 0, sizeof(place));
	smlm_zephyr_i2c_configure((void *)(uintptr_t)&bus, &smlm_zephyr_i2c_ready[0][0],
	    &place.client, parameters, NULL, CANCEL);
}

/* Begins a read of so many bytes from a register on. */
static bool
begin(uint8_t from, uint32_t wanted)
{
	const smlm_scope_t *const scope = &smlm_i2c_scopes[EXCHANGE];
	smlm_lent_t lent = { 0 };

	if (scope->open(&place.client, wanted, 0, 0, &lent) != 0)
		return (smlm_test_fail("a read is refused, of bytes", wanted));
	lent.room[0] = from;
	scope->close(&place.client, 1);
	return (true);
}

/* The engine's end, whatever its read is at, and then its memory is another's. */
static bool
give_up(uint32_t *most_us)
{
	const uint64_t began = smlm_zephyr_now();
	uint32_t us;

	smlm_bus_reset(&place.client, CANCEL);
	smlm_zephyr_i2c_quiesce();
	if (!smlm_test_told_quiet(smlm_zephyr_i2c_quiet))
		return (smlm_test_fail("no doorbell for the quiet", 0));
	us = us_since(began);
	if (us > QUIET_US)
		return (smlm_test_fail("quiet too late, us", us));
	if (us > *most_us)
		*most_us = us;
	return (true);
}

/* The sensor says its name to an engine that has just begun. */
static bool
says_its_name(void)
{
	const smlm_scope_t *const scope = &smlm_i2c_scopes[ANSWER];
	const uint64_t began = smlm_zephyr_now();
	smlm_lent_t lent = { 0 };
	uint64_t answer;
	uint8_t name;

	if (!begin(NAME, 1))
		return (false);
	do {
		answer = scope->open(&place.client, 0, 0, 0, &lent);
		if (us_since(began) > ANSWER_US)
			return (smlm_test_fail("no end of the next engine's read", 0));
	} while (answer == EMPTY);
	if (answer != 0)
		return (smlm_test_fail("the next engine's read, its error",
		    (uint32_t)answer));
	name = lent.bytes[0];
	scope->close(&place.client, lent.length);
	return (name == NAMED ||
	    smlm_test_fail("another name than 51 for the next engine", name));
}

/* One read that is cut off so long after its start.  Counts it if it was under way. */
static bool
cut_off(uint32_t after_us, uint32_t *cut, uint32_t *most_us)
{
	uint32_t none = 0;

	configure();
	if (!begin(GO_ON | NAME, WANTED))
		return (false);
	wait_us(after_us);
	*cut += !smlm_zephyr_i2c_quiet();
	if (!give_up(most_us))
		return (false);
	smlm_test_mark(&place, sizeof(place));
	wait_us(BEHIND_US);
	if (!smlm_test_is_marked(&place, sizeof(place)))
		return (smlm_test_fail("the place written behind the quiet", 0));
	if (!smlm_zephyr_i2c_quiet())
		return (smlm_test_fail("quiet no more", 0));
	configure();
	return (says_its_name() && give_up(&none));
}

static void
test_cut_off(void)
{
	uint32_t cut = 0, most_us = 0;

	for (uint32_t turn = 0; turn < TURNS; turn++) {
		const uint32_t after = turn * STEPS_US / (TURNS - 1);

		if (!cut_off(after, &cut, &most_us)) {
			smlm_test_say_value("us into the read", after);
			return;
		}
	}
	smlm_test_say_value("reads given up", TURNS);
	smlm_test_say_value("of them in their middle", cut);
	smlm_test_say_value("us until the quiet, at most", most_us);
	if (cut < TURNS / 2)
		(void)smlm_test_fail("too few in their middle", cut);
}

/* The firmware ends here and the chip halts, so nothing is said behind this line. */
void
smlm_zephyr_fault_record(const smlm_zephyr_fault_t *fault)
{
	(void)smlm_test_fail("a fatal error, by Zephyr's number", fault->reason);
}

void
smlm_zephyr_main(void)
{
	smlm_test_beacon();
	for (uint32_t run = 1;; run++) {
		wait_us(3000000);
		smlm_test_say("\r\nsensors' bus, run ");
		smlm_test_say_number(run);
		smlm_test_say("\r\n");
		smlm_test_failures = 0;
		test_cut_off();
		smlm_test_say(smlm_test_failures == 0 ? "sensors' bus: PASSED\r\n" :
		    "sensors' bus: FAILED\r\n");
	}
}
