/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus of a board (spi.c) and its entry in the board's table, whose name on every
 * board is SPI: one bus for the whole firmware.  The board's board.h states its pads, and
 * the slowest and the fastest clock that its controller makes.  Only a firmware with the
 * bus's driver, SMLM_ZEPHYR_SPI, has the entry.
 */

#ifndef SMLM_ZEPHYR_SPI_BUS_H
#define	SMLM_ZEPHYR_SPI_BUS_H

#ifdef SMLM_ZEPHYR_SPI

#include "board.h"
#include "smlm_kinds.h"
#include "spi.h"

/*
 * The parts that a program can have on the bus, and the bytes that an exchange with one
 * sends or brings back at most.
 */
enum { SMLM_ZEPHYR_SPI_PARTS = 3, SMLM_ZEPHYR_SPI_ROOM = 256 };

/* The age at which a turn is a broken chip's or a broken firmware's. */
enum { SMLM_ZEPHYR_SPI_TURN_MS = 1000 };

/* The longest turn: a room each way, at ten periods of the slowest clock for a byte. */
static_assert(2 * SMLM_ZEPHYR_SPI_ROOM * 10 / (SMLM_ZEPHYR_SPI_SLOWEST / 1000) <
    SMLM_ZEPHYR_SPI_TURN_MS / 4, "a turn that is far from too old");

/* A controller's DMA counts to 4095 at least in one piece of memory. */
static_assert(SMLM_ZEPHYR_SPI_ROOM <= 4095, "a room is one piece for the DMA");

extern smlm_bus_t	smlm_zephyr_spi_unit;
extern smlm_ready_t	smlm_zephyr_spi_ready[SMLM_ZEPHYR_SPI_PARTS];
void	smlm_zephyr_spi_attach(smlm_spi_part_t *part);

/* Whether the bus has no exchange that is to end. */
bool	smlm_zephyr_spi_quiet(void);

/*
 * The check of the bus's unit: 0, or the number here for a part whose select is a pad of a
 * PWM channel.  Such a pad takes a level at the end of a period and not at once, and is
 * driven from the engine's thread alone.
 */
enum { SMLM_ZEPHYR_SPI_SELECT_NOT_AT_ONCE = 1 };
smlm_unit_check_t	smlm_zephyr_spi_check;

/* What makes a bus of the pads that the board's board.h names: its unit, and its entry. */
#define	SMLM_ZEPHYR_SPI_UNIT						\
	{ .pins = (const uint16_t[]){ SMLM_ZEPHYR_SPI_CLOCK,		\
	    SMLM_ZEPHYR_SPI_OUT, SMLM_ZEPHYR_SPI_IN },			\
	    .pin_count = 3, .check = smlm_zephyr_spi_check }
#define	SMLM_ZEPHYR_SPI_ENTRY(in)					\
	SMLM_SPI_ENTRY((in), "SPI", &smlm_zephyr_spi_unit,		\
	    smlm_zephyr_spi_attach, SMLM_ZEPHYR_SPI_PARTS,		\
	    smlm_zephyr_spi_ready, SMLM_ZEPHYR_SPI_ROOM,		\
	    SMLM_ZEPHYR_SPI_SLOWEST, SMLM_ZEPHYR_SPI_FASTEST),

#else

#define	SMLM_ZEPHYR_SPI_UNIT		{ .pin_count = 0 }
#define	SMLM_ZEPHYR_SPI_ENTRY(in)

#endif /* SMLM_ZEPHYR_SPI */

#endif /* !SMLM_ZEPHYR_SPI_BUS_H */
