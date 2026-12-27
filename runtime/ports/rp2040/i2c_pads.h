/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C bus of an RP2040 board (i2c.c) and its entries in the board's table: one
 * bus for the whole firmware, on whichever pair of pads the bound entries name.
 * The chip fixes the pairs: an even GPIO is a data line, and the next is its clock.
 * So a board has an entry for each pair at its edge, under the names of the two
 * pads, data first, and I2C for the pair that its maker means for a bus.
 *
 * Every pair's unit has the bus beside the two pads, so all that is bound at one
 * time is parts of one pair, or of two names of one, which the load refuses.
 */

#ifndef SMLM_RP2040_I2C_PADS_H
#define	SMLM_RP2040_I2C_PADS_H

#include "i2c.h"
#include "smlm_kinds.h"

/*
 * The parts that a program can have on the bus, and the bytes that an exchange with
 * one sends or brings back at most.
 */
enum { SMLM_RP2040_I2C_PARTS = 4, SMLM_RP2040_I2C_ROOM = 32 };

/* The lines of a pair, as the bits of a set. */
enum { I2C_DATA = 1, I2C_CLOCK = 2, I2C_BOTH = 3 };

extern smlm_bus_client_t	smlm_rp2040_i2c_parts[SMLM_RP2040_I2C_PARTS];
extern smlm_ready_t		smlm_rp2040_i2c_ready[SMLM_RP2040_I2C_PARTS];
extern const smlm_range_t	smlm_rp2040_i2c_addresses[];

/*
 * The configuration of a part on the pair of each data line, whose name is all that
 * tells it: an entry's places are the bus's, whatever its pads.
 */
#define	SMLM_RP2040_I2C_PAIRS(ROW)					\
	ROW(0) ROW(2) ROW(4) ROW(6) ROW(8) ROW(10) ROW(12) ROW(14)	\
	ROW(16) ROW(18) ROW(20) ROW(24) ROW(26) ROW(28)
#define	SMLM_RP2040_I2C_CONFIGURE(data)					\
	smlm_device_configure_t	smlm_rp2040_i2c_configure_##data;
SMLM_RP2040_I2C_PAIRS(SMLM_RP2040_I2C_CONFIGURE)
#undef SMLM_RP2040_I2C_CONFIGURE

/* What makes of a list of a board's pairs the units' numbers, units and entries. */
#ifndef SMLM_RP2040_SEED_CLOCK_LEFT_OUT
#define	SMLM_RP2040_I2C_CLOCK(data)	((data) + 1)
#else
/* Seeded fault: a unit that does not say that it has the clock's pad too. */
#define	SMLM_RP2040_I2C_CLOCK(data)	(data)
#endif
#define	SMLM_RP2040_I2C_NUMBER(id, printed, data)	SMLM_I2C_UNIT_##id,
#define	SMLM_RP2040_I2C_UNIT(id, printed, data)				\
	[SMLM_I2C_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (data), SMLM_RP2040_I2C_CLOCK(data), \
		SMLM_RP2040_BUS_PIN },					\
	    .pin_count = 3 },
#define	SMLM_RP2040_I2C_ENTRY(id, printed, data)			\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device],	\
	    .calls = smlm_i2c_calls, .scopes = smlm_i2c_scopes,		\
	    .reset = smlm_bus_reset,					\
	    .configure = smlm_rp2040_i2c_configure_##data,		\
	    .state = smlm_rp2040_i2c_parts,				\
	    .ready = smlm_rp2040_i2c_ready, .name = (printed),		\
	    .admits = smlm_rp2040_i2c_addresses,			\
	    .ends = smlm_i2c_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_I2c_device,			\
	    .unit = SMLM_I2C_UNIT_##id,					\
	    .places = SMLM_RP2040_I2C_PARTS,				\
	    .place_bytes = sizeof(smlm_rp2040_i2c_parts[0]) },

#endif /* !SMLM_RP2040_I2C_PADS_H */
