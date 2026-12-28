/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The controller of a board's SPI bus (spi_bus.h) under the one driver of its parts
 * (spi.h), over one that moves bytes by DMA (smlm_zephyr.h).
 *
 * An exchange is one or two moves of bytes, each a way.  The controller makes the clock,
 * and a move ends as its last byte has been taken, whatever the part does.
 *
 * All of a turn but its start runs in the controller's handler, which is asked for the
 * first time by the start: so the processor is held for the select's times only where the
 * radio's handlers can have it, and an exchange of nothing is reported from there too.
 * The engine's thread keeps the handler out by the lock.
 */

#include "pins.h"
#include "smlm_zephyr.h"
#include "spi_bus.h"

/*
 * The select time, in microseconds: how long the select is low before the first clock and
 * behind the last, and every select is high before one falls.
 */
enum { SELECT_US = 1 };

/* What the turn at the hardware does. */
typedef enum turn : uint8_t {
	NONE,		/* no turn */
	ASKED,		/* the handler is to begin it */
	SENDING,
	RECEIVING
} turn_t;

static struct {
	uint64_t	began;		/* the turn's start */
	turn_t		turn;
	bool		claimed;	/* the pads are the controller's */
} work;

smlm_ready_t smlm_zephyr_spi_ready[SMLM_ZEPHYR_SPI_PARTS];

/* A select is a plain pad, whose level is its own and not that of an LED on it. */
static void
select_high(const smlm_bus_client_t *c, bool high)
{
	smlm_zephyr_pin_drive(c->part, high);
}

static void
claim(void)
{
	if (work.claimed)
		return;
	work.claimed = true;
	smlm_zephyr_spi_claim(smlm_zephyr_spi_pads.clock, smlm_zephyr_spi_pads.out,
	    smlm_zephyr_spi_pads.in);
}

static void
send(const smlm_bus_client_t *c)
{
	work.turn = SENDING;
	smlm_zephyr_spi_send(c->bytes, c->count);
}

static void
receive(const smlm_bus_client_t *c)
{
	uint32_t wanted = c->wanted;

#ifdef SMLM_ZEPHYR_SEED_ONE_BYTE_SHORT
	/* Seeded fault: the last byte of a reply is told and never came. */
	if (wanted > 1)
		wanted--;
#endif
	work.turn = RECEIVING;
	smlm_zephyr_spi_receive(c->bytes, wanted);
}

/*
 * The clock changes while every select is high, a select time before one falls, and the
 * first byte goes a select time behind that.
 */
static void
begin(const smlm_bus_client_t *c)
{
	const smlm_spi_part_t *const part = (const smlm_spi_part_t *)c;

	claim();
	smlm_zephyr_spi_open(part->rate, part->mode);
#ifndef SMLM_ZEPHYR_SEED_FALLS_AT_ONCE
	/* Left out by a seeded fault: the time that every select is high for. */
	smlm_zephyr_spi_pause(SELECT_US);
#endif
	select_high(c, false);
#ifndef SMLM_ZEPHYR_SEED_CLOCKED_AT_ONCE
	/* Left out by a seeded fault: the part's time before the first clock. */
	smlm_zephyr_spi_pause(SELECT_US);
#endif
	if (c->count > 0)
		send(c);
	else
		receive(c);
}

/*
 * The select rises a select time behind the end of the last clock.  The controller may
 * tell the last byte's arrival, which is in the middle of that clock.
 */
static void
finish(const smlm_bus_client_t *c)
{
	const smlm_spi_part_t *const part = (const smlm_spi_part_t *)c;

#ifndef SMLM_ZEPHYR_SEED_LAST_CLOCK_CUT
	smlm_zephyr_spi_pause(SELECT_US + smlm_zephyr_spi_half_us(part->rate));
#else
	/* Seeded fault: the rest of the last clock is no part of the wait. */
	(void)part;
	smlm_zephyr_spi_pause(SELECT_US);
#endif
	select_high(c, true);
	smlm_zephyr_spi_close();
}

static void
spi_start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	(void)unit;
	(void)client;
	work.began = smlm_zephyr_now();
	work.turn = ASKED;
	smlm_zephyr_spi_pend();
}

static uint32_t
spi_lock(smlm_bus_t *unit)
{
	(void)unit;
	return (smlm_zephyr_spi_lock());
}

static void
spi_unlock(smlm_bus_t *unit, uint32_t before)
{
	(void)unit;
	smlm_zephyr_spi_unlock(before);
}

static const smlm_bus_driver_t driver = { .start = spi_start,
	.abort = smlm_spi_no_abort, .alarm = smlm_spi_no_alarm, .lock = spi_lock,
	.unlock = spi_unlock };

smlm_bus_t smlm_zephyr_spi_unit = SMLM_SPI_UNIT(&driver);

/*
 * The controller's handler: a turn is to begin, or a move may have ended.  An interrupt
 * without either, which stayed pending behind what it told of, is none.
 */
void
smlm_zephyr_spi_event(void)
{
	const smlm_bus_client_t *const c = smlm_zephyr_spi_unit.first;
	uint32_t moved, error = 0;

	switch (work.turn) {
	case NONE:
		return;
	case ASKED:
		if (c->count > 0 || c->wanted > 0) {
			begin(c);
			return;
		}
		break;
	case SENDING:
	case RECEIVING:
		if (!smlm_zephyr_spi_moved(&moved))
			return;
#ifndef SMLM_ZEPHYR_SEED_SHORT_IS_WHOLE
		/* Left out by a seeded fault: the count that the controller tells. */
		if (moved != (work.turn == SENDING ? c->count : c->wanted))
			error = SMLM_SPI_FAILED;
#endif
		if (work.turn == SENDING && c->wanted > 0 && error == 0) {
			receive(c);
			return;
		}
		finish(c);
		break;
	}
#ifdef SMLM_ZEPHYR_SEED_TURN_NEVER_REPORTS
	/* Seeded fault: the turn stands behind its end. */
	return;
#endif
	work.turn = NONE;
	smlm_spi_report(&smlm_zephyr_spi_unit, error);
	smlm_zephyr_doorbell_ring();
}

bool
smlm_zephyr_spi_stands(void)
{
	const uint64_t bound = (uint64_t)smlm_zephyr_tick_hz *
	    SMLM_ZEPHYR_SPI_TURN_MS / 1000;
	const uint32_t before = smlm_zephyr_spi_lock();
	const bool stands = work.turn != NONE &&
	    smlm_zephyr_now() - work.began >= bound;

	smlm_zephyr_spi_unlock(before);
	return (stands);
}

bool
smlm_zephyr_spi_quiet(void)
{
	return (smlm_bus_quiet(&smlm_zephyr_spi_unit));
}

uint32_t
smlm_zephyr_spi_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	smlm_unit_binding_t part;

#ifdef SMLM_ZEPHYR_SEED_SELECT_ANYWHERE
	/* Seeded fault: a pad whose level does not change at once is a select. */
	return (0);
#endif
	for (uint32_t i = 0; i < bindings->count; i++) {
		bindings->at(bindings->of, i, &part);
		if (smlm_zephyr_has_channel(smlm_number_of(smlm_board.devices[
		    part.parameters[SMLM_KINDS_PARAMETER_Spi_device_select]].state))) {
			*index = i;
			return (SMLM_ZEPHYR_SPI_SELECT_NOT_AT_ONCE);
		}
	}
	return (0);
}

/*
 * The part's select is driven high, and what its start needs takes the place of what its
 * line states: the select's pad for its entry, and the clock's divisor for the rate.  The
 * pads of the bus wait for the first turn, by when every part of the engine has come
 * here; no transfer runs now, since an engine is made on a quiet port.
 */
void
smlm_zephyr_spi_attach(smlm_spi_part_t *part)
{
	const uint32_t pad =
	    smlm_number_of(smlm_board.devices[part->client.part].state);

	part->client.part = pad;
	part->rate = smlm_zephyr_spi_divisor(part->rate);
	smlm_zephyr_pin_drive(pad, true);
	work.claimed = false;
#ifdef SMLM_ZEPHYR_SEED_CLAIMED_FIRST
	/* Seeded fault: the bus's lines move while another part's select floats. */
	claim();
#endif
}
