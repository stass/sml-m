/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The SPI bus of the port (spi.c) and its entry in a board's table: one bus for the
 * whole firmware, on the three pads that the board's file names.  The chip gives every
 * pad one role of one of its two controllers, so the three are of one controller.
 *
 * The bus has two DMA channels of its own, which nothing else in a firmware asks for.
 */

#ifndef SMLM_RP2_SPI_PADS_H
#define	SMLM_RP2_SPI_PADS_H

#include "spi.h"

/*
 * The parts that a program can have on the bus, the bytes that an exchange with one
 * sends or brings back at most, and the slowest and the fastest clock, in hertz.  At
 * the fastest, eight bytes, which the controller holds, take more than 3 us to arrive,
 * so none is lost for want of a DMA channel that is so late.
 */
enum {
	SMLM_RP2_SPI_PARTS = 3,
	SMLM_RP2_SPI_ROOM = 256,
	SMLM_RP2_SPI_SLOWEST = 100000,
	SMLM_RP2_SPI_FASTEST = 20000000
};

/* The age at which a turn is a broken chip's or a broken firmware's. */
enum { SMLM_RP2_SPI_TURN_US = 1000000 };

/* The longest turn: a room each way, at ten periods of the slowest clock for a byte. */
static_assert(2 * SMLM_RP2_SPI_ROOM * 10 * (1000000 / SMLM_RP2_SPI_SLOWEST) <=
    SMLM_RP2_SPI_TURN_US / 4, "a turn that is far from too old");

/* The role of a pad, by the chip, and the controller that has it there. */
enum { SMLM_RP2_SPI_IN = 0, SMLM_RP2_SPI_CLOCK = 2, SMLM_RP2_SPI_OUT = 3 };
#define	SMLM_RP2_SPI_ROLE(pad)	((pad) % 4)
#define	SMLM_RP2_SPI_OF(pad)	((pad) / 8 % 2)

/* The three pads of the bus, by their GPIOs, of which a board's file has one. */
typedef struct smlm_rp2_spi_pads {
	uint8_t	clock, out, in;
} smlm_rp2_spi_pads_t;
extern const smlm_rp2_spi_pads_t smlm_rp2_spi_pads;

/*
 * What makes of a list of a board's one bus its pads, its unit's number, its unit and its
 * entry, whose name on every board is SPI.
 */
#define	SMLM_RP2_SPI_PADS(clock_pad, out_pad, in_pad)			\
	static_assert(SMLM_RP2_SPI_ROLE(clock_pad) == SMLM_RP2_SPI_CLOCK && \
	    SMLM_RP2_SPI_ROLE(out_pad) == SMLM_RP2_SPI_OUT &&		\
	    SMLM_RP2_SPI_ROLE(in_pad) == SMLM_RP2_SPI_IN &&		\
	    SMLM_RP2_SPI_OF(out_pad) == SMLM_RP2_SPI_OF(clock_pad) &&	\
	    SMLM_RP2_SPI_OF(in_pad) == SMLM_RP2_SPI_OF(clock_pad),	\
	    "the role that the chip gives the pad");			\
	const smlm_rp2_spi_pads_t smlm_rp2_spi_pads = {			\
	    (clock_pad), (out_pad), (in_pad) }

/* The unit that the bus's parts share, its driver's part of the entry. */
extern smlm_bus_t	smlm_rp2_spi_unit;
extern smlm_ready_t	smlm_rp2_spi_ready[SMLM_RP2_SPI_PARTS];
void			smlm_rp2_spi_attach(smlm_spi_part_t *part);

#define	SMLM_RP2_SPI_NUMBER(clock_pad, out_pad, in_pad)	SMLM_RP2_UNIT_SPI,
#define	SMLM_RP2_SPI_UNIT(clock_pad, out_pad, in_pad)			\
	[SMLM_RP2_UNIT_SPI] = {						\
	    .pins = (const uint16_t[]){ (clock_pad), (out_pad), (in_pad) }, \
	    .pin_count = 3 },
#define	SMLM_RP2_SPI_ENTRY(clock_pad, out_pad, in_pad)			\
	SMLM_SPI_ENTRY(SMLM_RP2_UNIT_SPI, "SPI", &smlm_rp2_spi_unit,	\
	    smlm_rp2_spi_attach,					\
	    SMLM_RP2_SPI_PARTS, smlm_rp2_spi_ready, SMLM_RP2_SPI_ROOM,	\
	    SMLM_RP2_SPI_SLOWEST, SMLM_RP2_SPI_FASTEST),

#endif /* !SMLM_RP2_SPI_PADS_H */
