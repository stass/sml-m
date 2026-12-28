/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The lines of an SPI bus as its parts see them: whoever plays a controller
 * tells of every change of a select and each byte, with its time in
 * nanoseconds, and of the clock as it is set.  The wire holds them to what a
 * part may rely on, answers as the selected part does, and keeps the last
 * transaction.
 */

#ifndef SMLM_SPI_WIRE_H
#define SMLM_SPI_WIRE_H

#include <stdbool.h>
#include <stdint.h>

#include "smlmicro.h"

/* The parts on the bus, and the most bytes of a transaction. */
enum { SPI_PARTS = 2, SPI_BYTES_MOST = 512 };

/* What a part may rely on, by the name of its breach. */
typedef enum {
	SPI_WIRE_HOLDS,
	SPI_NOT_ALONE,		/* a select falls where another is not high */
	SPI_NONE_SELECTED,	/* the clock moves with every select high */
	SPI_FALLS_SOON,		/* a select, behind the last one's rise */
	SPI_CLOCKED_SOON,	/* behind the select's fall */
	SPI_RISES_SOON,		/* a select, behind the end of the last clock */
	SPI_REPORTED_SOON,	/* the exchange, before its select rose */
	SPI_CLOCK_UNDER_SELECT,	/* it is set anew while a select is low */
	SPI_WRONG_MODE,
	SPI_WRONG_RATE
} smlm_spi_breach_t;

/* A select, which nothing drives until the part is attached. */
typedef enum { SPI_FLOATS, SPI_HIGH, SPI_LOW } smlm_spi_level_t;

typedef struct {
	uint32_t	part;
	uint32_t	count;			/* of the bytes clocked */
	uint8_t		sent[SPI_BYTES_MOST];	/* out of the board */
} smlm_spi_transaction_t;

typedef struct {
	/*
	 * Stated: the bus's select time, the clock that its controller is to
	 * make for each part, and the parts' ready flags, by which a report is
	 * seen: a case takes a part's signal before that part's next exchange.
	 */
	uint32_t	select_time;
	uint32_t	rates[SPI_PARTS];
	uint32_t	modes[SPI_PARTS];
	const smlm_ready_t *ready;
	/* What the part that is selected next puts on the line back. */
	uint8_t		answers[SPI_BYTES_MOST];

	/* Seen, from all zero on. */
	smlm_spi_breach_t	breach;		/* the first one */
	smlm_spi_level_t	selects[SPI_PARTS];
	uint64_t		moved;		/* when a select last did */
	uint64_t		clocked;	/* the end of the last clock */
	uint32_t		rate;
	uint32_t		mode;
	uint32_t		rises;		/* of any select that was low */
	smlm_spi_transaction_t	under_way;
	smlm_spi_transaction_t	last;		/* whose select rose last */
} smlm_spi_wire_t;

void	smlm_spi_wire_select(smlm_spi_wire_t *wire, uint32_t part, bool high,
	    uint64_t at);

/*
 * The clock as the hardware makes it: of a model of a controller's block, the
 * rate that its registers come to and not the one that was asked for.
 */
void	smlm_spi_wire_clock(smlm_spi_wire_t *wire, uint32_t rate,
	    uint32_t mode);

/*
 * The eight clocks between two times, which carry sent out of the board and
 * whose answer is the byte that they bring in.
 */
uint8_t	smlm_spi_wire_byte(smlm_spi_wire_t *wire, uint8_t sent,
	    uint64_t begins, uint64_t ends);

/* The name of a breach, as it stands above. */
const char	*smlm_spi_breach_name(smlm_spi_breach_t breach);

/* Whether every select is high. */
bool	smlm_spi_wire_rests(const smlm_spi_wire_t *wire);

#endif /* !SMLM_SPI_WIRE_H */
