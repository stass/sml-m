/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What every driver of an I2c.device does, as cases that a test runs over two
 * parts of one bus whose hardware it plays.  They reach the driver as the engine
 * does, through the functions of its device, and look at its ready flags.  They are
 * freestanding: a board runs them over its driver as a host does.
 */

#ifndef SMLM_I2C_CASES_H
#define SMLM_I2C_CASES_H

#include <stdbool.h>
#include <stdint.h>

#include "smlmicro.h"

/* The room of a part under test, in bytes: enough for a case's exchanges. */
enum { I2C_ROOM_LEAST = 4, I2C_ROOM_MOST = 64 };

/* The parts on the bus, two places of one entry. */
enum { I2C_PARTS = 2 };

/* How an exchange ends at the hardware. */
typedef enum {
	I2C_REPLIES,		/* whole, with the bytes that were wanted */
	I2C_NO_PART,		/* no part acknowledged the address */
	I2C_REFUSES,		/* the part did not acknowledge a byte sent */
	I2C_BREAKS_OFF		/* the bus failed behind the first bytes */
} smlm_i2c_end_t;

/* How much time passes in which the hardware ends nothing. */
typedef enum {
	I2C_A_RECOVERY,		/* what a data line that is held takes to be freed */
	I2C_A_TURN,		/* what one exchange has at the hardware */
	I2C_A_ROUND		/* what one has from its acceptance */
} smlm_i2c_wait_t;

/* An exchange as it is on the wire. */
typedef struct {
	uint32_t	address;
	uint32_t	count;		/* of the bytes sent */
	uint32_t	wanted;
	bool		stopped;	/* between the bytes sent and those read */
	uint8_t		bytes[I2C_ROOM_MOST];
} smlm_i2c_wire_t;

/*
 * A bus under test.  What the hardware does is done, and published to the
 * driver's functions, when the function that plays it returns, and the hardware
 * does nothing else by itself, but for an exchange of no byte either way: where
 * the controller cannot send an address alone, that one has replied when its start
 * returns.
 */
typedef struct {
	const smlm_device_t	*device;
	void *const		*parts;		/* the storage of its first places */
	uint32_t		 room;		/* of each part */
	uint32_t		 addresses[I2C_PARTS];
	/*
	 * Gives up the engine that has the parts, whatever is at the hardware, and once
	 * the bus is quiet configures both for the next, in other storage.
	 */
	void	(*renew)(void);
	/* The exchange that the hardware is at, an abandoned one too, if any. */
	bool	(*at_work)(smlm_i2c_wire_t *wire);
	/*
	 * That exchange ends by itself, also while it is being abandoned, with the
	 * first count bytes of a reply: as many as were wanted where it replies.
	 */
	void	(*finish)(smlm_i2c_end_t how, const uint8_t *bytes,
		    uint32_t count);
	/* Time passes, and what is due by then is done. */
	void	(*wait)(smlm_i2c_wait_t much);
	/* An exchange that is being abandoned is off the wire. */
	void	(*settle)(void);
	/*
	 * A part holds the data line, as one does that was cut off within a byte, and
	 * lets go of it after a few clocks.  NULL for a bus that has no lines.
	 */
	void	(*hold_data)(void);
} smlm_i2c_t;

/*
 * A case answers 0, or the line of the check that the driver failed.  seed is
 * the one of a random run, for the case that has one.
 */
typedef struct {
	const char	*name;
	uint32_t	(*run)(const smlm_i2c_t *bus, uint32_t seed);
} smlm_i2c_case_t;

enum { SMLM_I2C_CASES = 16 };

extern const smlm_i2c_case_t smlm_i2c_cases[SMLM_I2C_CASES];

#endif /* !SMLM_I2C_CASES_H */
