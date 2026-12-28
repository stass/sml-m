/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus of a board, from the entry in its table to Nordic's controller, over a model
 * of that (spim_model.h): the cases of every driver of an Spi.device; the clock of every
 * line; the interrupts of an exchange; a transfer that ends short; the pads; a select that
 * the board cannot drive at once; and a turn that does not end.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "spi_bus.h"
#include "spi_cases.h"
#include "spim_model.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* The pads of the bus, its unit and its entry. */
enum { CLOCK_PAD = 70, OUT_PAD = 72, IN_PAD = 73 };
SMLM_ZEPHYR_SPI_PADS(CLOCK_PAD, OUT_PAD, IN_PAD);
static const smlm_unit_t bus_unit = SMLM_ZEPHYR_SPI_UNIT;
static const smlm_device_t entry[] = { SMLM_ZEPHYR_SPI_ENTRY(0) };

/* The parts' selects, their entries in the board's table, and that of a channel's pad. */
enum { FIRST_PAD = 74, SECOND_PAD = 44, FIRST_ENTRY = 9, SECOND_ENTRY = 4,
	CHANNEL_ENTRY = 6 };
static const uint32_t pads[SPI_PARTS] = { FIRST_PAD, SECOND_PAD };
static const uint32_t entries[SPI_PARTS] = { FIRST_ENTRY, SECOND_ENTRY };
static const smlm_device_t devices[] = {
	[FIRST_ENTRY] = { .state = SMLM_NUMBER_STATE(FIRST_PAD) },
	[SECOND_ENTRY] = { .state = SMLM_NUMBER_STATE(SECOND_PAD) },
	[CHANNEL_ENTRY] = { .state = SMLM_NUMBER_STATE(CHANNEL_PAD) },
};
const smlm_board_t smlm_board = { .devices = devices, .device_count = COUNT(devices) };

enum { SELECT_TIME = 1000 };

typedef struct {
	uint32_t	rate, mode;
} line_t;

/* The second part's clock is above the entry's fastest. */
static const line_t lines_of_cases[SPI_PARTS] = { { 1000000, 0 }, { 62500000, 3 } };

/* The places of the two parts, as an arena has them. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t bytes[sizeof(smlm_spi_part_t) +
	    SMLM_ZEPHYR_SPI_ROOM];
} places[SPI_PARTS];
static smlm_spi_wire_t wire;
static const line_t *lines = lines_of_cases;

static uint8_t *
room_of(uint32_t part)
{
	return (places[part].bytes + sizeof(smlm_spi_part_t));
}

/* The fastest clock that the controller makes and that is not above rate. */
static uint32_t
best_clock(uint32_t rate)
{
	uint32_t divisor = 2;

	while (16000000 > (uint64_t)rate * divisor)
		divisor += NRF_SPIM_HAS_FREQUENCY ? divisor : 2;
	return (16000000 / divisor);
}

/* ----------------------------------------------------- the bus, as a case plays it */

static bool
at_work(void)
{
	return (spim_model_told().busy);
}

/* The bytes that the exchange on the wire has still to clock. */
static uint32_t
left(void)
{
	const smlm_bus_client_t *const c = smlm_zephyr_spi_unit.first;

	if (!at_work() || c == NULL || c->count + c->wanted == 0)
		return (0);
	/* The wire counts from the select's fall on, which the handler makes. */
	return (c->count + c->wanted -
	    (smlm_spi_wire_rests(&wire) ? 0 : wire.under_way.count));
}

static uint32_t
clock_bytes(uint32_t count)
{
	uint32_t moved = 0;

	while (moved < count && left() > 0) {
		if (spim_model_byte())
			moved++;
		else if (!spim_model_interrupt())
			break;
	}
	return (moved);
}

static void
finish(void)
{
	(void)clock_bytes(UINT32_MAX);
	(void)spim_model_interrupt();
}

/* The transfer that is on the wire, or that the handler starts, ends short. */
static void
fail(void)
{
	if (!spim_model_cut()) {
		(void)spim_model_interrupt();
		(void)spim_model_cut();
	}
	(void)spim_model_interrupt();
}

static void
configure(uint32_t part)
{
	const int64_t values[SMLM_KINDS_PARAMETERS_Spi_device] = {
		[SMLM_KINDS_PARAMETER_Spi_device_mode] = lines[part].mode,
		[SMLM_KINDS_PARAMETER_Spi_device_rate] = lines[part].rate,
		[SMLM_KINDS_PARAMETER_Spi_device_select] = entries[part],
	};

	entry->configure(entry->state, &smlm_zephyr_spi_ready[part], &places[part],
	    values, NULL, SMLM_KINDS_END_Spi_device_finish);
}

/* A new engine on a quiet port, with the lines as the test states them. */
static void
renew(void)
{
	for (uint32_t i = 0; i < SPI_PARTS && at_work(); i++)
		finish();
	memset(&wire, 0, sizeof(wire));
	spim_model_reset(&wire, pads);
	wire.select_time = SELECT_TIME;
	wire.ready = smlm_zephyr_spi_ready;
	memset(places, 0, sizeof(places));
	memset(smlm_zephyr_spi_ready, 0, sizeof(smlm_zephyr_spi_ready));
	smlm_zephyr_spi_unit.first = NULL;
	for (uint32_t i = 0; i < SPI_PARTS; i++) {
		wire.rates[i] = best_clock(lines[i].rate < SMLM_ZEPHYR_SPI_FASTEST ?
		    lines[i].rate : SMLM_ZEPHYR_SPI_FASTEST);
		wire.modes[i] = lines[i].mode;
		configure(i);
	}
}

/* An exchange of the part is accepted: count bytes out, each its place, and wanted back. */
static bool
begin(uint32_t part, uint32_t count, uint32_t wanted)
{
	const smlm_scope_t *const exchange =
	    &entry->scopes[SMLM_KINDS_OPERATION_Spi_device_exchange];
	smlm_lent_t lent;

	if (exchange->open(&places[part], wanted, 0, 0, &lent) != 0)
		return (false);
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)(0xff - i);
	exchange->close(&places[part], count);
	return (true);
}

/* What the taking of the part's outcome answers, which is 0 for one that is well. */
static uint64_t
outcome(uint32_t part)
{
	const smlm_scope_t *const answer =
	    &entry->scopes[SMLM_KINDS_OPERATION_Spi_device_answer];
	smlm_lent_t lent;
	const uint64_t error = answer->open(&places[part], 0, 0, 0, &lent);

	if (error == 0)
		answer->close(&places[part], 0);
	return (error);
}

static bool
complete(uint32_t part)
{
	finish();
	return (outcome(part) == 0);
}

/* ------------------------------------------------------------------------ the tests */

static void
test_cases(smlm_unit_t *unit)
{
	static const smlm_spi_t bus = { .device = entry,
	    .parts = { &places[0], &places[1] }, .room = SMLM_ZEPHYR_SPI_ROOM,
	    .wire = &wire, .renew = renew, .at_work = at_work, .clock = clock_bytes,
	    .finish = finish, .fail = fail };

	renew();
	for (uint32_t i = 0; i < SMLM_SPI_CASES; i++)
		for (uint32_t seed = 1; seed <= 20; seed++) {
			const uint32_t line = smlm_spi_cases[i].run(&bus, seed);

			if (line != 0) {
				smlm_unit_fail(unit, "spi_cases.c", (int)line,
				    smlm_spi_cases[i].name);
				printf("the wire: %s\n",
				    smlm_spi_breach_name(wire.breach));
			}
			SMLM_CHECK_EQ(unit, line, 0);
			renew();
		}
}

/* Every line's clock is the fastest that can be made and is not above it. */
static void
test_clocks(smlm_unit_t *unit)
{
	static const uint32_t rates[] = { SMLM_ZEPHYR_SPI_SLOWEST, 130000, 200000, 250000,
		499999, 500000, 999999, 1000000, 1350000, 2000000, 3000000, 5333334,
		7999999, SMLM_ZEPHYR_SPI_FASTEST, 62500000 };

	for (uint32_t i = 0; i < COUNT(rates); i++) {
		/* It stays, for the tests behind one that fails here. */
		static line_t both[SPI_PARTS];

		both[0] = (line_t){ rates[i], i % 4 };
		both[1] = (line_t){ rates[i], 3 - i % 4 };
		lines = both;
		renew();
		for (uint32_t part = 0; part < SPI_PARTS; part++) {
			SMLM_CHECK(unit, begin(part, 2, 1));
			finish();
			SMLM_CHECK_EQ(unit, wire.breach, SPI_WIRE_HOLDS);
			SMLM_CHECK_EQ(unit, wire.rate, wire.rates[part]);
			SMLM_CHECK(unit, wire.rate <= rates[i]);
			SMLM_CHECK_EQ(unit, wire.last.count, 3);
			/* The first bit is a one, and a zero goes out for the reply. */
			SMLM_CHECK_EQ(unit, wire.last.sent[0], 0xff);
			SMLM_CHECK_EQ(unit, wire.last.sent[2], 0);
			SMLM_CHECK_EQ(unit, spim_model_told().latency, 0);
		}
		lines = lines_of_cases;
	}
}

/* An exchange has an interrupt for its start and one for each way, whatever its length. */
static void
test_interrupts(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	count, wanted, interrupts;
	} counts[] = { { 1, 1, 3 }, { SMLM_ZEPHYR_SPI_ROOM, SMLM_ZEPHYR_SPI_ROOM, 3 },
		{ 1, 0, 2 }, { SMLM_ZEPHYR_SPI_ROOM, 0, 2 }, { 0, 1, 2 },
		{ 0, SMLM_ZEPHYR_SPI_ROOM, 2 }, { 0, 0, 1 } };

	for (uint32_t i = 0; i < COUNT(counts); i++) {
		renew();
		SMLM_CHECK(unit, begin(0, counts[i].count, counts[i].wanted));
		SMLM_CHECK(unit, !smlm_zephyr_spi_quiet());
		SMLM_CHECK(unit, complete(0));
		SMLM_CHECK(unit, !at_work() && smlm_zephyr_spi_quiet());
		SMLM_CHECK_EQ(unit, spim_model_told().interrupts, counts[i].interrupts);
	}
	/* The transfer is of the room itself. */
	SMLM_CHECK(unit, begin(1, 1, 0) && complete(1));
	SMLM_CHECK(unit, spim_model_told().sent_from == room_of(1));
	SMLM_CHECK(unit, begin(0, 0, 1) && complete(0));
	SMLM_CHECK(unit, spim_model_told().received_into == room_of(0));
}

/*
 * A transfer that ends before its count, each way, is never told as whole: the exchange
 * fails with its select high, and the next one is well.
 */
static void
test_short(smlm_unit_t *unit)
{
	for (uint32_t at = 0; at < 6; at++) {
		renew();
		SMLM_CHECK(unit, begin(0, 3, 3));
		SMLM_CHECK_EQ(unit, clock_bytes(at), at);
		fail();
		SMLM_CHECK(unit, !at_work() && smlm_spi_wire_rests(&wire));
		SMLM_CHECK_EQ(unit, wire.breach, SPI_WIRE_HOLDS);
		SMLM_CHECK_EQ(unit, smlm_zephyr_spi_ready[0].signaled, 1);
		SMLM_CHECK(unit, outcome(0) != 0);
		SMLM_CHECK(unit, begin(0, 3, 3) && complete(0));
		SMLM_CHECK_EQ(unit, wire.last.count, 6);
	}
}

/* The bus's pads are the controller's from the first exchange that moves a line on. */
static void
test_pads(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK(unit, begin(0, 0, 0) && complete(0));
	SMLM_CHECK(unit, !spim_model_told().claimed);
	SMLM_CHECK(unit, begin(0, 1, 0) && complete(0));
	SMLM_CHECK(unit, spim_model_told().claimed);
}

/* A part's select, as the check of the bus's unit is handed it. */
static void
binding_at(const void *of, uint32_t index, smlm_unit_binding_t *out)
{
	const int64_t *const selects = of;
	static int64_t values[SMLM_KINDS_PARAMETERS_Spi_device];

	values[SMLM_KINDS_PARAMETER_Spi_device_select] = selects[index];
	*out = (smlm_unit_binding_t){ .entry = entry, .parameters = values };
}

/* A pad of a PWM channel is no select, whichever part has it. */
static void
test_selects(smlm_unit_t *unit)
{
	static const int64_t selects[] = { FIRST_ENTRY, SECOND_ENTRY, CHANNEL_ENTRY };
	smlm_unit_bindings_t bindings = { .at = binding_at, .of = selects, .count = 2 };
	uint32_t index = 7;

	SMLM_CHECK(unit, bus_unit.check == smlm_zephyr_spi_check);
	SMLM_CHECK_EQ(unit, smlm_zephyr_spi_check(&bindings, &index), 0);
	bindings.count = 3;
	SMLM_CHECK_EQ(unit, smlm_zephyr_spi_check(&bindings, &index),
	    SMLM_ZEPHYR_SPI_SELECT_NOT_AT_ONCE);
	SMLM_CHECK_EQ(unit, index, 2);
}

/* A turn is too old at a second and no sooner, and one that has ended never is. */
static void
test_turn_stands(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK(unit, !smlm_zephyr_spi_stands());
	SMLM_CHECK(unit, begin(0, 1, 1));
	spim_model_pass(999900000);
	SMLM_CHECK(unit, !smlm_zephyr_spi_stands());
	SMLM_CHECK(unit, complete(0));
	spim_model_pass(2000000000);
	SMLM_CHECK(unit, !smlm_zephyr_spi_stands());
	/* The turn's age is its own, and none of the time that it waited. */
	SMLM_CHECK(unit, begin(0, 1, 1) && begin(1, 1, 1));
	spim_model_pass(900000000);
	finish();
	spim_model_pass(900000000);
	SMLM_CHECK(unit, !smlm_zephyr_spi_stands());
	spim_model_pass(200000000);
	SMLM_CHECK(unit, smlm_zephyr_spi_stands() && !smlm_zephyr_spi_quiet());
	finish();
	SMLM_CHECK(unit, !smlm_zephyr_spi_stands());
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_cases),
	SMLM_UNIT_CASE(test_clocks),
	SMLM_UNIT_CASE(test_interrupts),
	SMLM_UNIT_CASE(test_short),
	SMLM_UNIT_CASE(test_pads),
	SMLM_UNIT_CASE(test_selects),
	SMLM_UNIT_CASE(test_turn_stands),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
