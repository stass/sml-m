/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Parts on an I2C bus on every port: the one driver of the kind I2c.device,
 * over a bus that its clients share.  A port adds the driver of its controller,
 * which is a smlm_bus_driver_t, a clock, and the configuration of a device, which
 * finds the bus from the entry's own state and calls smlm_i2c_configure.
 *
 * A device's storage is its client of the bus with the room behind it, whose bytes
 * are the most that an exchange sends or brings back.  An entry states it as
 * SMLM_I2C_STORAGE of those bytes, and has smlm_bus_reset for its reset.
 *
 * All the parts of a bus hear one clock, and each states the fastest that it bears.  So
 * the bus runs at the slowest that a part of its engine states: a port keeps one word for
 * a bus, its clock, which smlm_i2c_configure brings down to each part's speed, and has it
 * for every exchange.  An engine configures all its parts before the first exchange, so
 * the clock never changes under one; and the port clears the word where an engine ends.
 */

#ifndef SMLM_I2C_H
#define	SMLM_I2C_H

#include <stdint.h>

#include "bus.h"
#include "smlm_kind_I2c_device.h"

/* The clocks that a controller makes, in hertz: the two ends of the kind's range. */
enum {
	SMLM_I2C_SLOW = SMLM_KINDS_LEAST_I2c_device_speed,
	SMLM_I2C_FAST = SMLM_KINDS_GREATEST_I2c_device_speed
};

/*
 * The controller's side.  A start is one transfer with the part of the
 * client's 7-bit address, part: count bytes are written, and then wanted bytes
 * are read behind a repeated start, with no stop between the two.  With no
 * bytes to write it is a read alone, and with none wanted a write alone.  With
 * neither it is the address alone, and a controller that cannot send that
 * reports it without an error, from its handler as any other.  A program can ask
 * for one, and one that is never reported would hold the bus.  A transfer ends
 * with a stop, also one that failed, wherever the controller still has the bus.
 *
 * SMLM_I2C_NO_ANSWER is an address or a written byte that the part did not
 * acknowledge.  Everything else is SMLM_I2C_FAILED: a line that stays low, a bus
 * that another controller won, a transfer that broke off.
 */
enum {
	SMLM_I2C_NO_ANSWER = SMLM_BUS_DRIVER_ERRORS,
	SMLM_I2C_FAILED
};

/*
 * The one report of a start, on the terms of smlm_bus_report, which a controller
 * calls in its place: with one of the errors above, or with 0 for a transfer that
 * came to its end, all the wanted bytes having arrived.
 */
void		smlm_i2c_report(smlm_bus_t *bus, uint32_t error, uint64_t now);

/*
 * The port's side: the time, on the clock that the bus's bounds, its alarm and
 * its reports go by.  Called on the engine's thread.
 */
uint64_t	smlm_i2c_now(void);

#define	SMLM_I2C_STORAGE(bytes)						\
	{ .fixed = sizeof(smlm_bus_client_t) + (bytes) }

extern smlm_kinds_calls_I2c_device_t	smlm_i2c_calls;
extern smlm_kinds_scopes_I2c_device_t	smlm_i2c_scopes;

/*
 * Makes a client of bus in the storage of a device's place, which is zero and has
 * bytes of room, from the place's ready flag and the values of the binding.  *clock is
 * the bus's, in hertz, and 0 before the first part of an engine.
 */
void	smlm_i2c_configure(void *storage, uint32_t bytes, smlm_bus_t *bus,
	    uint32_t *clock, smlm_ready_t *ready, const int64_t parameters[]);

/*
 * What an entry admits of its parts: their addresses, and behind them the speeds, both or
 * the slow one alone, as the entry's range_counts says.
 */
#ifndef SMLM_I2C_SEED_ANY_SPEED
#define	SMLM_I2C_ADMITS(least, most)					\
	{ { (least), (most) }, { SMLM_I2C_SLOW, SMLM_I2C_SLOW },	\
	    { SMLM_I2C_FAST, SMLM_I2C_FAST } }
#else
/* Seeded fault: a speed that no controller makes. */
#define	SMLM_I2C_ADMITS(least, most)					\
	{ { (least), (most) }, { SMLM_I2C_SLOW, SMLM_I2C_FAST - 1 },	\
	    { SMLM_I2C_FAST, SMLM_I2C_FAST } }
#endif
extern const uint8_t	smlm_i2c_both_speeds[SMLM_KINDS_PARAMETERS_I2c_device];
extern const uint8_t	smlm_i2c_slow_alone[SMLM_KINDS_PARAMETERS_I2c_device];

/* The kind's one end policy: an exchange that waits or runs is given up. */
extern const uint8_t	smlm_i2c_every_end[SMLM_KINDS_ENDS_I2c_device];

#endif /* !SMLM_I2C_H */
