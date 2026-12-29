/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C buses of a board under Zephyr (i2c.c) and their entries in the board's
 * table.  The board's board.h says how many it has, SMLM_ZEPHYR_I2C_BUSES, and the
 * bytes that an exchange with a part sends or brings back at most, SMLM_ZEPHYR_I2C_ROOM,
 * which its controller has to be able to move.  Its table lists each bus in a row: the
 * entry's name, the bus's number, which is its place in the property buses of the
 * devicetree's node zephyr,user, its data pad, its clock pad, the least and the greatest
 * address that a part may have there, and the speeds that the bus admits, one of i2c.h's
 * two lists.
 */

#ifndef SMLM_ZEPHYR_I2C_BUSES_H
#define	SMLM_ZEPHYR_I2C_BUSES_H

#include "board.h"
#include "i2c.h"
#include "smlm_kinds.h"

/* The parts that a program can have on one bus. */
enum { SMLM_ZEPHYR_I2C_PARTS = 4 };

/* An entry's own state: the bus's number and its pads. */
typedef struct smlm_zephyr_i2c_bus {
	uint32_t	number;
	uint32_t	data;
	uint32_t	clock;
} smlm_zephyr_i2c_bus_t;

extern smlm_ready_t
	smlm_zephyr_i2c_ready[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS];
smlm_device_configure_t	smlm_zephyr_i2c_configure;

/* The port quiesces, behind the resets of the engine's parts. */
void	smlm_zephyr_i2c_quiesce(void);

/* Whether no bus has a transfer or an alarm that is to come. */
bool	smlm_zephyr_i2c_quiet(void);

/* Expands a board's list of buses into unit numbers, units and entries. */
#define	SMLM_ZEPHYR_I2C_NUMBER(id, printed, bus, data, clock, least, most, speeds) \
	SMLM_I2C_UNIT_##id,
#define	SMLM_ZEPHYR_I2C_UNIT(id, printed, bus, data, clock, least, most, speeds) \
	[SMLM_I2C_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (data), (clock) },		\
	    .pin_count = 2 },
#define	SMLM_ZEPHYR_I2C_ENTRY(id, printed, bus, data, clock, least, most, speeds) \
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device],	\
	    .calls = smlm_i2c_calls, .scopes = smlm_i2c_scopes,		\
	    .reset = smlm_bus_reset,					\
	    .configure = smlm_zephyr_i2c_configure,			\
	    .state = (void *)(uintptr_t)				\
		&(const smlm_zephyr_i2c_bus_t){ (bus), (data), (clock) }, \
	    .ready = smlm_zephyr_i2c_ready[bus], .name = (printed),	\
	    .admits = (const smlm_range_t[])SMLM_I2C_ADMITS(least, most), \
	    .range_counts = (speeds),					\
	    .ends = smlm_i2c_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_I2c_device,			\
	    .unit = SMLM_I2C_UNIT_##id,					\
	    .places = SMLM_ZEPHYR_I2C_PARTS,				\
	    .storage = SMLM_I2C_STORAGE(SMLM_ZEPHYR_I2C_ROOM) },

#endif /* !SMLM_ZEPHYR_I2C_BUSES_H */
