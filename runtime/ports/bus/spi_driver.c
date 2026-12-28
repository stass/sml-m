/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of parts on an SPI bus: spi.h.  The bus has every rule of an
 * exchange; this says which case of the kind each of its answers is.
 */

#include <stddef.h>

#include "spi.h"

/* The time that the unit is told at every call. */
enum { NO_CLOCK = 0 };

const uint8_t smlm_spi_every_end[SMLM_KINDS_ENDS_Spi_device] = {
	SMLM_KINDS_END_Spi_device_finish };

/* The unit's functions of a device take its client, which begins the part. */
static_assert(offsetof(smlm_spi_part_t, client) == 0,
    "a part's state begins with its client");

void
smlm_spi_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_spi_bus_t *bus = state;
	smlm_spi_part_t *part = storage;
	const int64_t rate = parameters[SMLM_KINDS_PARAMETER_Spi_device_rate];

	(void)strings;
	(void)end;
	part->client.bus = bus->unit;
	part->client.bytes = part->room;
#ifdef SMLM_SPI_SEED_ROOM_BEHIND
	/* Seeded fault: the last byte of the room is not of the place. */
	part->client.bytes++;
#endif
	part->client.ready = ready;
	part->client.size = bus->room;
	part->client.part = (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_Spi_device_select];
	part->rate = (uint32_t)rate;
#ifndef SMLM_SPI_SEED_ANY_RATE
	/* Left out by a seeded fault: the fastest clock of the bus. */
	if (rate > bus->fastest)
		part->rate = bus->fastest;
#endif
#ifndef SMLM_SPI_SEED_MODE_LEFT
	/* Left out by a seeded fault: every part is of mode 0. */
	part->mode = (uint32_t)parameters[SMLM_KINDS_PARAMETER_Spi_device_mode];
#endif
	bus->attach(part);
}

/* A negative count is more, as a word, than any part has room for. */
static uint64_t
open_exchange(void *state, uint32_t wanted, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)second;
	(void)third;
	switch (smlm_bus_lend_room(state, wanted, lent)) {
	case SMLM_BUS_LENT:
		return (0);
#ifndef SMLM_SPI_SEED_TOO_LARGE_WAITS
	/* Left out by a seeded fault: what no waiting mends. */
	case SMLM_BUS_TOO_LONG:
		return (SMLM_KINDS_ERROR_Spi_device_exchange_TooLarge);
#endif
	default:
		return (SMLM_KINDS_ERROR_Spi_device_exchange_Busy);
	}
}

static void
close_exchange(void *state, uint32_t count)
{
#ifdef SMLM_SPI_SEED_SECOND_BUFFER
	/* Seeded fault: the transfer is of a copy. */
	static uint8_t copy[256];
	smlm_bus_client_t *client = state;

	for (uint32_t i = 0; i < count; i++)
		copy[i] = client->bytes[i];
	client->bytes = copy;
#endif
	smlm_bus_accept(state, count, NO_CLOCK);
}

static uint64_t
open_answer(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	switch (smlm_bus_lend_reply(state, lent)) {
	case SMLM_BUS_LENT:
		return (0);
	case SMLM_BUS_EMPTY:
	case SMLM_BUS_BUSY:	/* the reply is lent already */
#ifdef SMLM_SPI_SEED_FAILURE_UNTOLD
	/* Seeded fault: the controller's error is told as no outcome yet. */
	case SMLM_SPI_FAILED:
#endif
		return (SMLM_KINDS_ERROR_Spi_device_answer_Empty);
	default:
		return (SMLM_KINDS_ERROR_Spi_device_answer_Unavailable);
	}
}

void
smlm_spi_no_abort(smlm_bus_t *unit)
{
	(void)unit;
}

void
smlm_spi_no_alarm(smlm_bus_t *unit, uint64_t at)
{
	(void)unit;
	(void)at;
}

/* The transfer is of the first in the queue until the unit has the report. */
void
smlm_spi_report(smlm_bus_t *unit, uint32_t error)
{
	const uint32_t arrived = unit->first->wanted;

	smlm_bus_report(unit, error, error == 0 ? arrived : 0, NO_CLOCK);
}

smlm_kinds_calls_Spi_device_t smlm_spi_calls = {
	[SMLM_KINDS_OPERATION_Spi_device_answer] = NULL,
	[SMLM_KINDS_OPERATION_Spi_device_exchange] = NULL };

smlm_kinds_scopes_Spi_device_t smlm_spi_scopes = {
	[SMLM_KINDS_OPERATION_Spi_device_answer] = { .open = open_answer,
	    .close = smlm_bus_taken },
	[SMLM_KINDS_OPERATION_Spi_device_exchange] = { .open = open_exchange,
	    .close = close_exchange, .discard = smlm_bus_discard } };
