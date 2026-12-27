/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The I2C buses of a board under Zephyr (i2c.c) and their entries in the board's
 * table.  The board's board.h says how many it has, SMLM_ZEPHYR_I2C_BUSES, and its
 * table lists each in a row: the entry's name, the bus's number, which is its place in
 * the property buses of the devicetree's node zephyr,user, its data pad, its clock pad,
 * and the least and the greatest address that a part may have there.
 */

#ifndef SMLM_ZEPHYR_I2C_BUSES_H
#define	SMLM_ZEPHYR_I2C_BUSES_H

#include "board.h"
#include "i2c.h"
#include "smlm_kinds.h"

/*
 * The parts that a program can have on one bus, and the bytes that an exchange with
 * one sends or brings back at most.
 */
enum { SMLM_ZEPHYR_I2C_PARTS = 4, SMLM_ZEPHYR_I2C_ROOM = 32 };

typedef struct smlm_zephyr_i2c_pads {
	uint32_t	data;
	uint32_t	clock;
} smlm_zephyr_i2c_pads_t;

/* The board's table has the pads of each bus, by its number. */
extern const smlm_zephyr_i2c_pads_t	smlm_zephyr_i2c_pads[SMLM_ZEPHYR_I2C_BUSES];

extern smlm_bus_client_t
	smlm_zephyr_i2c_parts[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS];
extern smlm_ready_t
	smlm_zephyr_i2c_ready[SMLM_ZEPHYR_I2C_BUSES][SMLM_ZEPHYR_I2C_PARTS];
smlm_device_configure_t	smlm_zephyr_i2c_configure;

/* Whether no bus has a transfer or an alarm that is to come. */
bool	smlm_zephyr_i2c_quiet(void);

/* Expands a board's list of buses into unit numbers, pads, units and entries. */
#define	SMLM_ZEPHYR_I2C_NUMBER(id, printed, bus, data, clock, least, most)	\
	SMLM_I2C_UNIT_##id,
#define	SMLM_ZEPHYR_I2C_PADS(id, printed, bus, data, clock, least, most)	\
	[bus] = { (data), (clock) },
#define	SMLM_ZEPHYR_I2C_UNIT(id, printed, bus, data, clock, least, most)	\
	[SMLM_I2C_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (data), (clock) },		\
	    .pin_count = 2 },
#define	SMLM_ZEPHYR_I2C_ENTRY(id, printed, bus, data, clock, least, most)	\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_I2c_device],	\
	    .calls = smlm_i2c_calls, .scopes = smlm_i2c_scopes,		\
	    .reset = smlm_bus_reset,					\
	    .configure = smlm_zephyr_i2c_configure,			\
	    .state = smlm_zephyr_i2c_parts[bus],			\
	    .ready = smlm_zephyr_i2c_ready[bus], .name = (printed),	\
	    .admits = (const smlm_range_t[SMLM_KINDS_PARAMETERS_I2c_device]){ \
		[SMLM_KINDS_PARAMETER_I2c_device_address] = {		\
		    (least), (most) } },				\
	    .ends = smlm_i2c_every_end,					\
	    .end_count = SMLM_KINDS_ENDS_I2c_device,			\
	    .unit = SMLM_I2C_UNIT_##id,					\
	    .places = SMLM_ZEPHYR_I2C_PARTS,				\
	    .place_bytes = sizeof(smlm_zephyr_i2c_parts[0][0]) },

#endif /* !SMLM_ZEPHYR_I2C_BUSES_H */
