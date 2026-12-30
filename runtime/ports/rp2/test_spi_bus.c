/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The controller of the port's SPI bus over a model of its hardware (spi_model.h), as
 * the entry of a board's table has it: the cases of every driver of an Spi.device, with a
 * DMA that is prompt and with one that is late; the clock of every line; what no byte is
 * lost by; the interrupts of an exchange; and a turn that does not end.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "host_waits.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "spi_cases.h"
#include "spi_pads.h"
#include "unit.h"
#include "unit_turn.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* The pads of the bus, and its entry. */
enum { CLOCK_PAD = 18, OUT_PAD = 19, IN_PAD = 16 };
enum { SMLM_RP2_UNIT_SPI };
SMLM_RP2_SPI_PADS(CLOCK_PAD, OUT_PAD, IN_PAD);
static const smlm_device_t entry[] = {
	SMLM_RP2_SPI_ENTRY(CLOCK_PAD, OUT_PAD, IN_PAD)
};

/* The parts' selects: their pads, and the entries of these in the board's table. */
enum { FIRST_PAD = 17, SECOND_PAD = 5, FIRST_ENTRY = 9, SECOND_ENTRY = 4 };
static const uint32_t pads[SPI_PARTS] = { FIRST_PAD, SECOND_PAD };
static const uint32_t entries[SPI_PARTS] = { FIRST_ENTRY, SECOND_ENTRY };
static const smlm_device_t devices[] = {
	[FIRST_ENTRY] = { .state = SMLM_NUMBER_STATE(FIRST_PAD) },
	[SECOND_ENTRY] = { .state = SMLM_NUMBER_STATE(SECOND_PAD) },
};
const smlm_board_t smlm_board = { .devices = devices, .device_count = COUNT(devices) };

/*
 * How late the DMA may be: the fastest clock leaves it so long, and a little more, until
 * the receiving queue overruns.
 */
enum { LATE_NS = 3000 };

enum { SELECT_TIME = 1000 };

typedef struct {
	uint32_t	rate, mode;
} line_t;

/* The second part's clock is above the entry's fastest. */
static const line_t lines_of_cases[SPI_PARTS] = { { 1000000, 0 }, { 62500000, 3 } };

/* The places of the two parts, as an arena has them. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t bytes[sizeof(smlm_spi_part_t) +
	    SMLM_RP2_SPI_ROOM];
} places[SPI_PARTS];
static smlm_spi_wire_t wire;
static const line_t *lines = lines_of_cases;
static uint32_t late;

static uint8_t *
room_of(uint32_t part)
{
	return (places[part].bytes + sizeof(smlm_spi_part_t));
}

/* The fastest clock that the controller's two divisors make and that is not above rate. */
static uint32_t
best_clock(uint32_t rate)
{
	uint32_t best = 0;

	for (uint32_t even = 2; even <= 254; even += 2)
		for (uint32_t then = 1; then <= 256; then++)
			if ((uint64_t)rate * even * then >= SPI_BLOCK_CLOCK_HZ &&
			    SPI_BLOCK_CLOCK_HZ / (even * then) > best)
				best = SPI_BLOCK_CLOCK_HZ / (even * then);
	return (best);
}

/* ----------------------------------------------------- the bus, as a case plays it */

static bool
at_work(void)
{
	return (spi_model_state().line);
}

/* The bytes that the exchange on the wire has still to clock. */
static uint32_t
left(void)
{
	const smlm_bus_client_t *const c = smlm_rp2_spi_unit.first;

	if (!at_work() || c == NULL || c->count + c->wanted == 0)
		return (0);
	return (c->count + c->wanted - wire.under_way.count);
}

static uint32_t
clock_bytes(uint32_t count)
{
	uint32_t moved = 0;

	while (moved < count && left() > 0 && spi_model_byte()) {
		moved++;
		while (left() > 0 && spi_model_interrupt())
			;
	}
	return (moved);
}

static void
finish(void)
{
	(void)clock_bytes(UINT32_MAX);
	(void)spi_model_interrupt();
}

static void
configure(uint32_t part)
{
	const int64_t values[SMLM_KINDS_PARAMETERS_Spi_device] = {
		[SMLM_KINDS_PARAMETER_Spi_device_mode] = lines[part].mode,
		[SMLM_KINDS_PARAMETER_Spi_device_rate] = lines[part].rate,
		[SMLM_KINDS_PARAMETER_Spi_device_select] = entries[part],
	};

	entry->configure(entry->state, &smlm_rp2_spi_ready[part], &places[part], values,
	    NULL, SMLM_KINDS_END_Spi_device_finish);
}

/* A new engine on a quiet machine, with the lines as the test states them. */
static void
renew(void)
{
	for (uint32_t i = 0; i < SPI_PARTS && at_work(); i++)
		finish();
	memset(&wire, 0, sizeof(wire));
	spi_model_reset(&wire, pads, late);
	wire.select_time = SELECT_TIME;
	wire.ready = smlm_rp2_spi_ready;
	memset(places, 0, sizeof(places));
	memset(smlm_rp2_spi_ready, 0, sizeof(smlm_rp2_spi_ready));
	smlm_rp2_spi_unit.first = NULL;
	for (uint32_t i = 0; i < SPI_PARTS; i++) {
		wire.rates[i] = best_clock(lines[i].rate < SMLM_RP2_SPI_FASTEST ?
		    lines[i].rate : SMLM_RP2_SPI_FASTEST);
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
		lent.room[i] = (uint8_t)(i + 1);
	exchange->close(&places[part], count);
	return (true);
}

/* The exchange runs to its end, and the part's outcome is taken; false where none is. */
static bool
complete(uint32_t part)
{
	const smlm_scope_t *const answer =
	    &entry->scopes[SMLM_KINDS_OPERATION_Spi_device_answer];
	smlm_lent_t lent;

	finish();
	if (answer->open(&places[part], 0, 0, 0, &lent) != 0)
		return (false);
	answer->close(&places[part], 0);
	return (true);
}

/* ------------------------------------------------------------------------ the tests */

static void
run_cases(smlm_unit_t *unit)
{
	static const smlm_spi_t bus = { .device = entry,
	    .parts = { &places[0], &places[1] }, .room = SMLM_RP2_SPI_ROOM,
	    .wire = &wire, .renew = renew, .at_work = at_work, .clock = clock_bytes,
	    .finish = finish };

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

static void
test_cases(smlm_unit_t *unit)
{
	late = 0;
	renew();
	run_cases(unit);
	late = LATE_NS;
	renew();
	run_cases(unit);
	late = 0;
}

/* Every line's clock is the fastest that can be made and is not above it. */
static void
test_clocks(smlm_unit_t *unit)
{
	static const uint32_t rates[] = { SMLM_RP2_SPI_SLOWEST, 100001, 123456, 244140,
		400000, 999999, 1000000, 1350000, 2000000, 3000000, 4000000, 8000000,
		10000000, 12500000, 15624999, 15625000, SMLM_RP2_SPI_FASTEST, 62500000 };

	for (uint32_t i = 0; i < COUNT(rates); i++) {
		const line_t both[SPI_PARTS] = { { rates[i], i % 4 },
			{ rates[i], 3 - i % 4 } };

		lines = both;
		renew();
		for (uint32_t part = 0; part < SPI_PARTS; part++) {
			SMLM_CHECK(unit, begin(part, 2, 1));
			finish();
			SMLM_CHECK_EQ(unit, wire.breach, SPI_WIRE_HOLDS);
			SMLM_CHECK_EQ(unit, wire.rate, wire.rates[part]);
			SMLM_CHECK(unit, wire.rate <= rates[i]);
			SMLM_CHECK_EQ(unit, wire.last.count, 3);
		}
		lines = lines_of_cases;
	}
}

/* Whole rooms at the fastest clock, with a DMA that is as late as it may be. */
static void
test_none_lost(smlm_unit_t *unit)
{
	static const line_t fastest[SPI_PARTS] = { { 62500000, 1 }, { 62500000, 3 } };
	uint32_t wrong = 0;

	lines = fastest;
	late = LATE_NS;
	renew();
	for (uint32_t part = 0; part < SPI_PARTS; part++) {
		for (uint32_t i = 0; i < SMLM_RP2_SPI_ROOM; i++)
			wire.answers[SMLM_RP2_SPI_ROOM + i] = (uint8_t)(3 * i + part);
		SMLM_CHECK(unit, begin(part, SMLM_RP2_SPI_ROOM, SMLM_RP2_SPI_ROOM));
		finish();
		SMLM_CHECK_EQ(unit, spi_model_state().lost, 0);
		SMLM_CHECK(unit, !at_work());
		SMLM_CHECK_EQ(unit, smlm_rp2_spi_ready[part].signaled, 1);
		for (uint32_t i = 0; i < SMLM_RP2_SPI_ROOM; i++)
			wrong += room_of(part)[i] != (uint8_t)(3 * i + part);
		SMLM_CHECK_EQ(unit, wrong, 0);
	}
	lines = lines_of_cases;
	late = 0;
	renew();
}

/* No exchange is on the wire, and none waits for it. */
static bool
is_quiet(void)
{
	return (!at_work() && smlm_bus_quiet(&smlm_rp2_spi_unit));
}

/* The host that waits for the quiet of an exchange. */
static smlm_host_waits_t host = { .quiet = is_quiet };

static void
rung(void)
{
	(void)smlm_host_reads(&host);
}

/*
 * An exchange has an interrupt for each way that it goes, whatever its length, and a host
 * that waits for its end is woken by the last.
 */
static void
test_interrupts(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	count, wanted, interrupts;
	} counts[] = { { 1, 1, 2 }, { SMLM_RP2_SPI_ROOM, SMLM_RP2_SPI_ROOM, 2 },
		{ 1, 0, 1 }, { SMLM_RP2_SPI_ROOM, 0, 1 }, { 0, 1, 1 },
		{ 0, SMLM_RP2_SPI_ROOM, 1 }, { 0, 0, 1 } };

	for (uint32_t i = 0; i < COUNT(counts); i++) {
		renew();
		SMLM_CHECK(unit, begin(0, counts[i].count, counts[i].wanted));
		spi_model_rung = rung;
		SMLM_CHECK(unit, !smlm_host_reads(&host));
		SMLM_CHECK(unit, complete(0));
		SMLM_CHECK(unit, host.knows);
		SMLM_CHECK_EQ(unit, spi_model_state().interrupts, counts[i].interrupts);
	}
	/* The transfer is of the room itself. */
	SMLM_CHECK(unit, begin(1, 1, 0));
	SMLM_CHECK(unit, spi_model_state().sent_from == room_of(1));
	SMLM_CHECK(unit, complete(1));
	SMLM_CHECK(unit, begin(0, 0, 1));
	SMLM_CHECK(unit, spi_model_state().received_into == room_of(0));
	SMLM_CHECK(unit, complete(0));
}

/* The bus's pads are the controller's from the first start on, the one in pulled up. */
static void
test_pads(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, spi_model_state().pads, 0);
	SMLM_CHECK(unit, begin(0, 0, 0));
	SMLM_CHECK(unit, complete(0));
	SMLM_CHECK_EQ(unit, spi_model_state().pads, 0);
	SMLM_CHECK(unit, begin(0, 1, 0));
	SMLM_CHECK(unit, complete(0));
	SMLM_CHECK_EQ(unit, spi_model_state().pads,
	    1u << CLOCK_PAD | 1u << OUT_PAD | 1u << IN_PAD);
	SMLM_CHECK_EQ(unit, spi_model_state().pulled_up, 1u << IN_PAD);
}

/* A turn is too old at a second and no sooner, and one that has ended never is. */
static void
test_turn_stands(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	SMLM_CHECK(unit, begin(0, 1, 1));
	spi_model_pass(999900000);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	SMLM_CHECK(unit, complete(0));
	spi_model_pass(2000000000);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	/* The turn's age is its own, and none of the time that it waited. */
	SMLM_CHECK(unit, begin(0, 1, 1) && begin(1, 1, 1));
	spi_model_pass(900000000);
	finish();
	spi_model_pass(900000000);
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
	spi_model_pass(200000000);
	SMLM_CHECK(unit, smlm_rp2_turn_stands());
	finish();
	SMLM_CHECK(unit, !smlm_rp2_turn_stands());
}

/* A channel that the DMA has halted reports nothing, and its turn grows old. */
static void
test_halted(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK(unit, begin(0, 0, 4));
	SMLM_CHECK_EQ(unit, clock_bytes(2), 2);
	spi_model_halt();
	SMLM_CHECK(unit, spi_model_interrupt());
	SMLM_CHECK_EQ(unit, smlm_rp2_spi_ready[0].signaled, 0);
	SMLM_CHECK(unit, at_work());
	spi_model_pass(1000000000);
	SMLM_CHECK(unit, smlm_rp2_turn_stands());
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_cases),
	SMLM_UNIT_CASE(test_clocks),
	SMLM_UNIT_CASE(test_none_lost),
	SMLM_UNIT_CASE(test_interrupts),
	SMLM_UNIT_CASE(test_pads),
	SMLM_UNIT_CASE(test_turn_stands),
	SMLM_UNIT_CASE(test_halted),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
