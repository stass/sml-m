/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus on a board: exchanges of two parts by turns, at every speed and in every
 * mode, with no part wired.  With a wire from the bus's data out to its data in, what the
 * controller sends while a reply comes in is the reply; with nothing wired the data in is
 * high.  Each run finds out for itself which of the two it has, and says so.
 *
 * The driver has the controller send zeros for a reply.  The test puts other bytes in
 * their place, by which a bit that is taken early or late shows.
 *
 * It needs nobody: it says what it finds as lines of text on the board's console, a run
 * behind another, and each run ends with a line that says whether it passed.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "spi_bus.h"
#include "test_beacon.h"
#include "test_says.h"
#include "test_spi_pad.h"

enum {
	EXCHANGE = SMLM_KINDS_OPERATION_Spi_device_exchange,
	ANSWER = SMLM_KINDS_OPERATION_Spi_device_answer,
	PARTS = 2,
	ROOM = SMLM_ZEPHYR_SPI_ROOM,
	ROOMS = 20,		/* that go each way at each speed */
	LEFT = 0xa5,
	GUARD = 16,
	OPEN = 0xff,		/* what an input with a pull-up reads */
	/* Behind the age at which a turn is too old. */
	BOUND_US = 2000000,
	/*
	 * What an exchange may take beside its bits: the filling and the comparing of a
	 * room here, its selects and three interrupts.  The next slower clock takes more.
	 */
	BESIDE_US = 200,
};

/* The parts' selects, which nobody hears. */
static const smlm_device_t selects[PARTS] = {
	{ .state = SMLM_NUMBER_STATE(SMLM_ZEPHYR_SPI_FIRST_SELECT) },
	{ .state = SMLM_NUMBER_STATE(SMLM_ZEPHYR_SPI_SECOND_SELECT) },
};
const smlm_board_t smlm_board = { .devices = selects, .device_count = PARTS };

static const smlm_device_t bus[] = { SMLM_ZEPHYR_SPI_ENTRY(0) };

/* The parts' places as an arena has them, and behind each what the controller leaves. */
static struct {
	alignas(SMLM_ARENA_ALIGN) uint8_t bytes[sizeof(smlm_spi_part_t) + ROOM + GUARD];
} places[PARTS];

/* The least and the greatest that the controllers here make, and some between them. */
static const uint32_t rates[] = { SMLM_ZEPHYR_SPI_FASTEST, 4000000, 2700000, 2000000,
	1600000, 1000000, 500000, 250000, SMLM_ZEPHYR_SPI_SLOWEST };

/* What is sent for a reply: every place of a byte is a one and a zero, beside either. */
static const uint8_t patterns[] = { 0x00, 0x35, 0xca, 0x80, 0x01 };

static bool wired;

static uint8_t *
room_of(uint32_t part)
{
	return (places[part].bytes + sizeof(smlm_spi_part_t));
}

/* ------------------------------------------------------------------ the bus */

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

static bool
falls_quiet(void)
{
	const uint64_t began = smlm_zephyr_now();

	while (!smlm_zephyr_spi_quiet())
		if (us_since(began) > BOUND_US)
			return (smlm_test_fail("not quiet, an exchange that never ended", 0));
	return (true);
}

static bool
begin(uint32_t part, uint32_t count, uint32_t wanted)
{
	smlm_lent_t lent = { 0 };

	if (bus->scopes[EXCHANGE].open(&places[part], wanted, 0, 0, &lent) != 0)
		return (smlm_test_fail("an exchange is refused, of the part", part));
	for (uint32_t i = 0; i < count; i++)
		lent.room[i] = (uint8_t)(LEFT + 29 * i);
	bus->scopes[EXCHANGE].close(&places[part], count);
	return (true);
}

/*
 * Waits for the part's report and takes the reply.  Adds to *wrong the bytes of it that
 * are not the one that is due.
 */
static bool
finish(uint32_t part, uint32_t wanted, uint8_t due, uint32_t *wrong)
{
	const volatile uint32_t *const signaled = &smlm_zephyr_spi_ready[part].signaled;
	const uint64_t began = smlm_zephyr_now();
	smlm_lent_t lent = { 0 };

	while (*signaled == 0)
		if (us_since(began) > BOUND_US)
			return (smlm_test_fail("an exchange never told of, of the part", part));
	smlm_zephyr_spi_ready[part].signaled = 0;
	if (bus->scopes[ANSWER].open(&places[part], 0, 0, 0, &lent) != 0)
		return (smlm_test_fail("the controller moved fewer bytes, of the part", part));
	if (lent.length != wanted)
		(void)smlm_test_fail("a reply of another length", (uint32_t)lent.length);
	for (uint32_t i = 0; i < wanted; i++)
		if (room_of(part)[i] != due)
			(*wrong)++;
	bus->scopes[ANSWER].close(&places[part], 0);
	return (true);
}

/*
 * Both parts for a new engine, with one line, and an exchange behind that: by the first
 * one the controller takes the pads, and the driver's byte for a reply in place of ours.
 */
static bool
configure(uint32_t rate, uint32_t mode)
{
	uint32_t wrong = 0;

	if (!falls_quiet())
		return (false);
	__builtin_memset(places, 0, sizeof(places));
	for (uint32_t i = 0; i < PARTS; i++) {
		const int64_t values[SMLM_KINDS_PARAMETERS_Spi_device] = {
			[SMLM_KINDS_PARAMETER_Spi_device_mode] = mode,
			[SMLM_KINDS_PARAMETER_Spi_device_rate] = rate,
			[SMLM_KINDS_PARAMETER_Spi_device_select] = i,
		};

		__builtin_memset(room_of(i) + ROOM, LEFT, GUARD);
		smlm_zephyr_spi_ready[i].signaled = 0;
		bus->configure(bus->state, &smlm_zephyr_spi_ready[i], &places[i], values,
		    NULL, SMLM_KINDS_END_Spi_device_finish);
	}
	return (begin(0, 1, 0) && finish(0, 0, 0, &wrong));
}

/* ------------------------------------------------------------------- the cases */

/* Whether the bus's data in has its data out on it.  Another level than either fails. */
static void
look_for_wire(void)
{
	uint32_t zeros = 0, ones = 0;

	wired = false;
	if (!configure(SMLM_ZEPHYR_SPI_SLOWEST, 0) || !begin(0, 1, ROOM) ||
	    !finish(0, ROOM, 0, &ones))
		return;
	for (uint32_t i = 0; i < ROOM; i++)
		zeros += room_of(0)[i] == OPEN ? 1 : 0;
	wired = ones == 0;
	smlm_test_say(wired ? "a wire from data out to data in\r\n" :
	    "no wire: the data in is high\r\n");
	if (ones != 0 && zeros != ROOM)
		(void)smlm_test_fail("neither: bytes that are not zero", ones);
}

/*
 * Rooms by turns of the two parts at one clock, each reply of one byte throughout, and
 * the time that they take: their bits', and not much beside.
 */
static void
test_line(uint32_t rate, uint32_t mode)
{
	const uint32_t divisor = smlm_zephyr_spi_divisor(rate);
	/* The controller divides 16 MHz. */
	const uint32_t bits_us = 2 * ROOM * 8 * ROOMS * divisor / 16;
	uint64_t began;
	uint32_t us, wrong = 0;

	if (!configure(rate, mode))
		return;
	began = smlm_zephyr_now();
	for (uint32_t i = 0; i < ROOMS; i++) {
		const uint8_t sent = patterns[i % sizeof(patterns)];

		smlm_test_spi_reply(sent);
		if (!begin(i % PARTS, ROOM, ROOM) ||
		    !finish(i % PARTS, ROOM, wired ? sent : OPEN, &wrong))
			return;
	}
	us = us_since(began);
	smlm_test_say_number(16000 / divisor);
	smlm_test_say(" kHz of ");
	smlm_test_say_number(rate / 1000);
	smlm_test_say(" asked, mode ");
	smlm_test_say_number(mode);
	smlm_test_say(": 20 rooms each way in ");
	smlm_test_say_number(us);
	smlm_test_say(" us, by the bits ");
	smlm_test_say_number(bits_us);
	smlm_test_say(", wrong ");
	smlm_test_say_number(wrong);
	smlm_test_say("\r\n");
	if (wrong > 0)
		(void)smlm_test_fail("bytes that came in wrong", wrong);
	if (us < bits_us - bits_us / 100)
		(void)smlm_test_fail("a clock above the line's, us", us);
#ifndef SMLM_ZEPHYR_SPI_RADIO
	/* The radio's interrupts come between the exchanges. */
	if (us > bits_us + bits_us / 100 + ROOMS * BESIDE_US)
		(void)smlm_test_fail("a slower clock, or time lost, us", us);
#endif
	for (uint32_t i = 0; i < PARTS * GUARD; i++)
		if (room_of(i / GUARD)[ROOM + i % GUARD] != LEFT) {
			(void)smlm_test_fail("written behind the room, at", i);
			return;
		}
}

/* The shortest exchanges, of no byte to three each way. */
static void
test_short(void)
{
	uint32_t wrong = 0;

	if (!configure(1000000, 0))
		return;
	smlm_test_spi_reply(0x35);
	for (uint32_t i = 0; i < 16; i++)
		if (!begin(0, i / 4, i % 4) ||
		    !finish(0, i % 4, wired ? 0x35 : OPEN, &wrong))
			return;
	smlm_test_say_value("exchanges of 0 to 3 bytes each way, wrong", wrong);
	if (wrong > 0)
		(void)smlm_test_fail("bytes that came in wrong", wrong);
}

/* An exchange goes on behind its engine's end, and then nothing writes its place. */
static void
test_given_up(void)
{
	const uint8_t *const place = (const uint8_t *)places;

	if (!configure(SMLM_ZEPHYR_SPI_SLOWEST, 0) || !begin(0, ROOM, ROOM))
		return;
	wait_us(2000);
	bus->reset(&places[0], SMLM_KINDS_END_Spi_device_finish);
	if (smlm_zephyr_spi_quiet())
		(void)smlm_test_fail("quiet with an exchange", 0);
	if (!falls_quiet())
		return;
	__builtin_memset(places, LEFT, sizeof(places));
	wait_us(50000);
	for (uint32_t i = 0; i < sizeof(places); i++)
		if (place[i] != LEFT) {
			(void)smlm_test_fail("a place written at", i);
			return;
		}
	smlm_test_say("an exchange that outlasts its engine\r\n");
}

/* No pad of the test's is asked to tell of its changes. */
void
smlm_zephyr_pin_changed(uint32_t pin)
{
	(void)pin;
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
		smlm_test_say("\r\nSPI bus, " SMLM_ZEPHYR_SPI_SAYS ", run ");
		smlm_test_say_number(run);
		smlm_test_say("\r\n");
		smlm_test_failures = 0;
		look_for_wire();
		test_short();
		test_given_up();
		for (uint32_t i = 0; i < sizeof(rates) / sizeof(rates[0]); i++)
			for (uint32_t mode = 0; mode < 4; mode++)
				test_line(rates[i], mode);
		smlm_test_say(smlm_test_failures > 0 ? "SPI bus: FAILED\r\n" : wired ?
		    "SPI bus: PASSED, with the wire\r\n" :
		    "SPI bus: PASSED without a wire, times and counts alone\r\n");
	}
}
