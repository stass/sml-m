/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The controller of the port's SPI bus (spi_pads.h, spi_block.h) under the one driver
 * of its parts (spi.h).
 *
 * An exchange is one or two moves of bytes, each of which sends as many as it takes:
 * the room goes out and what comes is dropped, and then zeros go out and the room is
 * filled.  The controller makes the clock, and a move ends as its last byte has been
 * taken, whatever the part does.
 *
 * All that runs here in an interrupt has the lowest priority.
 */

#include "rp2.h"
#include "pins.h"
#include "spi_block.h"
#include "spi_pads.h"
#include "unit_turn.h"

/* The longest turn: a room each way, at ten periods of the slowest clock for a byte. */
static_assert(2 * SMLM_RP2_SPI_ROOM * 10 * (1000000 / SMLM_RP2_SPI_SLOWEST) <=
    SMLM_RP2_TURN_STANDS_US / 4, "a turn that is far from too old");

/* What the turn at the hardware does. */
typedef enum turn : uint8_t {
	NONE,		/* no turn */
	NOTHING,	/* an exchange of nothing, which is to be reported */
	SENDING,
	RECEIVING
} turn_t;

static struct {
	spi_block_t	 block;
	turn_t		 turn;
	/* Where the bytes go that nobody wants, and the zero that goes out. */
	volatile uint8_t spare;
} work;

smlm_ready_t smlm_rp2_spi_ready[SMLM_RP2_SPI_PARTS];

/* The room goes out, whose count of bytes is not 0. */
static void
send(const smlm_bus_client_t *c)
{
	work.turn = SENDING;
	spi_block_move(&work.block, c->bytes, &work.spare, false, c->count);
#ifdef SMLM_RP2_SEED_ONE_INTERRUPT_MORE
	/* Seeded fault: the handler is called for a move that has only begun. */
	spi_block_pend();
#endif
}

static void
receive(const smlm_bus_client_t *c)
{
	uint32_t wanted = c->wanted;

#ifdef SMLM_RP2_SEED_ONE_BYTE_SHORT
	/* Seeded fault: the last byte of a reply is told and never came. */
	if (wanted > 1)
		wanted--;
#endif
	work.turn = RECEIVING;
#ifndef SMLM_RP2_SEED_SPARE_KEPT
	/* Left out by a seeded fault: zeros go out, and not what came last. */
	work.spare = 0;
#endif
	spi_block_move(&work.block, &work.spare, c->bytes, true, wanted);
}

/* The pads of the bus are the controller's from the first exchange on. */
static void
claim(void)
{
	spi_block_claim(smlm_rp2_spi_pads.clock);
	spi_block_claim(smlm_rp2_spi_pads.out);
	spi_block_claim(smlm_rp2_spi_pads.in);
}

/*
 * The clock changes while every select is high, a pause before one falls, and the first
 * byte goes a pause behind that.
 */
static void
spi_start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	const smlm_spi_part_t *const part = (const smlm_spi_part_t *)client;

	(void)unit;
	smlm_rp2_turn_begins(SMLM_RP2_TURN_SPI);
	spi_block_line_on();
	if (client->count == 0 && client->wanted == 0) {
		work.turn = NOTHING;
		spi_block_pend();
		return;
	}
	claim();
	spi_block_clock(&work.block, part->rate);
#ifndef SMLM_RP2_SEED_FALLS_AT_ONCE
	/* Left out by a seeded fault: the time that every select is high for. */
	spi_block_pause();
#endif
	smlm_pin_drive(client->part, false);
#ifndef SMLM_RP2_SEED_CLOCKED_AT_ONCE
	/* Left out by a seeded fault: the part's time before the first clock. */
	spi_block_pause();
#endif
	if (client->count > 0)
		send(client);
	else
		receive(client);
}

static const smlm_bus_driver_t driver = { .start = spi_start,
	.abort = smlm_bus_no_abort, .alarm = smlm_bus_no_alarm,
	.lock = smlm_rp2_unit_lock, .unlock = smlm_rp2_unit_unlock };

smlm_bus_t smlm_rp2_spi_unit = SMLM_BUS_UNTIMED(&driver);

/*
 * The select rises a pause behind the end of the last clock, which the byte that it
 * brought in does not tell: that is taken in the middle of it.
 */
static void
finish(const smlm_bus_client_t *c)
{
#ifndef SMLM_RP2_SEED_LAST_CLOCK_CUT
	/* Left out by a seeded fault: the rest of the last clock. */
	while (spi_block_clocking(&work.block))
		;
#endif
	spi_block_pause();
	smlm_pin_drive(c->part, true);
}

/*
 * The end of a move, or an exchange of nothing.  A channel that was halted reports
 * nothing, since the other may be at work still: its turn grows too old.  An interrupt
 * that stayed pending behind the end that it told of is none.
 */
void
smlm_rp2_spi_irq(void)
{
	const smlm_bus_client_t *const c = smlm_rp2_spi_unit.first;
	const turn_t turn = work.turn;

#ifdef SMLM_RP2_SEED_TURN_NEVER_REPORTS
	/* Seeded fault: a turn that has no end. */
	spi_block_line_off();
	return;
#endif
	if (turn == NONE)
		return;
	if (turn != NOTHING) {
		const spi_block_end_t end = spi_block_end();

#ifndef SMLM_RP2_SEED_HALT_REPORTED
		if (end != SPI_BLOCK_THROUGH)
			return;
#else
		/* Seeded fault: an error of the bus of memory is taken for the end. */
		if (end == SPI_BLOCK_NOT_YET)
			return;
#endif
		if (turn == SENDING && c->wanted > 0) {
			receive(c);
			return;
		}
		finish(c);
	}
	work.turn = NONE;
	smlm_rp2_turn_ends(SMLM_RP2_TURN_SPI);
	spi_block_line_off();
	smlm_spi_report(&smlm_rp2_spi_unit, 0);
#ifndef SMLM_RP2_SEED_QUIET_UNRUNG
	/* Left out by a seeded fault: a host that waits for the quiet sleeps on. */
	smlm_rp2_doorbell_ring();
#endif
}

/*
 * The word of the fastest clock that the controller can make and that is not above rate,
 * in a mode.  Of an even divisor, the smallest second that divides enough is the best.
 */
static uint32_t
clock_of(uint32_t rate, uint32_t mode)
{
#ifndef SMLM_RP2_SEED_RATE_ABOVE
	const uint32_t least = (SPI_BLOCK_CLOCK_HZ + rate - 1) / rate;
#else
	/* Seeded fault: a clock that is a little above the line's. */
	const uint32_t least = SPI_BLOCK_CLOCK_HZ / rate;
#endif
	uint32_t best = UINT32_MAX, word = 0;

	for (uint32_t even = 2; even <= 254; even += 2) {
		const uint32_t then = (least + even - 1) / even;

		if (then <= 256 && even * then < best) {
			best = even * then;
			word = spi_block_clock_word(even, then, mode);
		}
	}
	return (word);
}
static_assert(SPI_BLOCK_CLOCK_HZ / SMLM_RP2_SPI_SLOWEST <= 254 * 256,
    "divisors for the slowest clock");

/*
 * The part's select is driven high, and what its start needs takes the place of what its
 * line states: the select's pad for its entry, and the word of its clock for the rate.
 * The bus's lines wait for the first start, by when every part of the engine has come
 * here.  The controller is set up once, for every part and every engine.
 */
void
smlm_rp2_spi_attach(smlm_spi_part_t *part)
{
	const uint32_t pad =
	    smlm_number_of(smlm_board.devices[part->client.part].state);

	part->client.part = pad;
	part->rate = clock_of(part->rate, part->mode);
	smlm_pin_release(pad);
	smlm_pin_drive(pad, true);
	if (!spi_block_is_set_up(&work.block))
		spi_block_set_up(&work.block, SMLM_RP2_SPI_OF(smlm_rp2_spi_pads.clock));
	spi_block_prepare(smlm_rp2_spi_pads.clock, false);
	spi_block_prepare(smlm_rp2_spi_pads.out, false);
	spi_block_prepare(smlm_rp2_spi_pads.in, true);
#ifdef SMLM_RP2_SEED_CLAIMED_FIRST
	/* Seeded fault: the bus's lines move while another part's select floats. */
	claim();
#endif
}
