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

#ifndef SMLM_RP2_I2C_PADS_H
#define	SMLM_RP2_I2C_PADS_H

#include "i2c.h"
#include "smlm_kinds.h"

/*
 * The parts that a program can have on the bus, and the bytes that an exchange with
 * one sends or brings back at most.
 */
enum { SMLM_RP2_I2C_PARTS = 4, SMLM_RP2_I2C_ROOM = 32 };

/* The lines of a pair, as the bits of a set. */
enum { I2C_DATA = 1, I2C_CLOCK = 2, I2C_BOTH = 3 };

/* The controller that the chip connects to a pad, by one rule on every package. */
#define	SMLM_RP2_I2C_OF(pad)	((pad) / 2 % 2)

/* An entry's own state: the GPIO of its data line, which names the pair. */
typedef struct smlm_rp2_i2c_pair {
	uint32_t	data;
} smlm_rp2_i2c_pair_t;

extern smlm_ready_t		smlm_rp2_i2c_ready[SMLM_RP2_I2C_PARTS];
extern const smlm_range_t	smlm_rp2_i2c_admits[];
smlm_device_configure_t		smlm_rp2_i2c_configure;

/* What makes of a list of a board's pairs the units' numbers, units and entries. */
#ifndef SMLM_RP2_SEED_CLOCK_LEFT_OUT
#define	SMLM_RP2_I2C_CLOCK(data)	((data) + 1)
#else
/* Seeded fault: a unit that does not say that it has the clock's pad too. */
#define	SMLM_RP2_I2C_CLOCK(data)	(data)
#endif
#define	SMLM_RP2_I2C_NUMBER(id, printed, data)	SMLM_I2C_UNIT_##id,
#define	SMLM_RP2_I2C_UNIT(id, printed, data)				\
	[SMLM_I2C_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (data), SMLM_RP2_I2C_CLOCK(data), \
		SMLM_RP2_BUS_PIN },					\
	    .pin_count = 3 },
/* An entry of a pair, and of one that a part of the board hears at no known speed. */
#define	SMLM_RP2_I2C_ENTRY(id, printed, data)				\
	SMLM_RP2_I2C_ENTRY_AT(id, printed, data, smlm_i2c_both_speeds)
#define	SMLM_RP2_I2C_SLOW_ENTRY(id, printed, data)			\
	SMLM_RP2_I2C_ENTRY_AT(id, printed, data, smlm_i2c_slow_alone)
#define	SMLM_RP2_I2C_ENTRY_AT(id, printed, data, speeds)		\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device],	\
	    .calls = smlm_i2c_calls, .scopes = smlm_i2c_scopes,		\
	    .reset = smlm_bus_reset,					\
	    .configure = smlm_rp2_i2c_configure,			\
	    .state = (void *)(uintptr_t)				\
		&(const smlm_rp2_i2c_pair_t){ (data) },			\
	    .ready = smlm_rp2_i2c_ready, .name = (printed),		\
	    .admits = smlm_rp2_i2c_admits,				\
	    .range_counts = (speeds),					\
	    .ends = smlm_i2c_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_I2c_device,			\
	    .unit = SMLM_I2C_UNIT_##id,					\
	    .places = SMLM_RP2_I2C_PARTS,				\
	    .storage = SMLM_I2C_STORAGE(SMLM_RP2_I2C_ROOM) },

#endif /* !SMLM_RP2_I2C_PADS_H */
