/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The lines of an SPI bus: spi_wire.h. */

#include "spi_wire.h"

const char *
smlm_spi_breach_name(smlm_spi_breach_t breach)
{
	static const char *const names[] = {
		[SPI_WIRE_HOLDS] = "SPI_WIRE_HOLDS",
		[SPI_NOT_ALONE] = "SPI_NOT_ALONE",
		[SPI_NONE_SELECTED] = "SPI_NONE_SELECTED",
		[SPI_FALLS_SOON] = "SPI_FALLS_SOON",
		[SPI_CLOCKED_SOON] = "SPI_CLOCKED_SOON",
		[SPI_RISES_SOON] = "SPI_RISES_SOON",
		[SPI_REPORTED_SOON] = "SPI_REPORTED_SOON",
		[SPI_CLOCK_UNDER_SELECT] = "SPI_CLOCK_UNDER_SELECT",
		[SPI_WRONG_MODE] = "SPI_WRONG_MODE",
		[SPI_WRONG_RATE] = "SPI_WRONG_RATE",
	};

	return (names[breach]);
}

static void
breached(smlm_spi_wire_t *wire, smlm_spi_breach_t breach)
{
	if (wire->breach == SPI_WIRE_HOLDS)
		wire->breach = breach;
}

/* The part whose select is low, or SPI_PARTS. */
static uint32_t
selected(const smlm_spi_wire_t *wire)
{
	uint32_t part = 0;

	while (part < SPI_PARTS && wire->selects[part] != SPI_LOW)
		part++;
	return (part);
}

bool
smlm_spi_wire_rests(const smlm_spi_wire_t *wire)
{
	for (uint32_t part = 0; part < SPI_PARTS; part++)
		if (wire->selects[part] != SPI_HIGH)
			return (false);
	return (true);
}

static void
rise(smlm_spi_wire_t *wire, uint32_t part, uint64_t at)
{
	if (wire->ready[part].signaled != 0)
		breached(wire, SPI_REPORTED_SOON);
	if (at < wire->clocked + wire->select_time)
		breached(wire, SPI_RISES_SOON);
	wire->rises++;
	wire->last = wire->under_way;
}

static void
fall(smlm_spi_wire_t *wire, uint32_t part, uint64_t at)
{
	if (!smlm_spi_wire_rests(wire))
		breached(wire, SPI_NOT_ALONE);
	if (at < wire->moved + wire->select_time)
		breached(wire, SPI_FALLS_SOON);
	wire->under_way = (smlm_spi_transaction_t){ .part = part };
}

void
smlm_spi_wire_select(smlm_spi_wire_t *wire, uint32_t part, bool high,
    uint64_t at)
{
	if (!high)
		fall(wire, part, at);
	else if (wire->selects[part] == SPI_LOW)
		rise(wire, part, at);
	wire->selects[part] = high ? SPI_HIGH : SPI_LOW;
	wire->moved = at;
}

void
smlm_spi_wire_clock(smlm_spi_wire_t *wire, uint32_t rate, uint32_t mode)
{
	if ((rate != wire->rate || mode != wire->mode) &&
	    selected(wire) != SPI_PARTS)
		breached(wire, SPI_CLOCK_UNDER_SELECT);
	wire->rate = rate;
	wire->mode = mode;
}

uint8_t
smlm_spi_wire_byte(smlm_spi_wire_t *wire, uint8_t sent, uint64_t begins,
    uint64_t ends)
{
	smlm_spi_transaction_t *t = &wire->under_way;
	const uint32_t part = selected(wire);

	if (part == SPI_PARTS) {
		breached(wire, SPI_NONE_SELECTED);
		return (0);
	}
	if (begins < wire->moved + wire->select_time)
		breached(wire, SPI_CLOCKED_SOON);
	if (wire->mode != wire->modes[part])
		breached(wire, SPI_WRONG_MODE);
	if (wire->rate != wire->rates[part])
		breached(wire, SPI_WRONG_RATE);
	wire->clocked = ends;
	if (t->count++ >= SPI_BYTES_MOST)
		return (0);
	t->sent[t->count - 1] = sent;
	return (wire->answers[t->count - 1]);
}
