/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The parts of a board's I2C buses under test as an engine hands them to their driver:
 * an app has a part at each address on each bus, in the storage that the load of the
 * app reserved.  Engines follow one another, in two arenas by turns.  What one leaves is
 * overwritten once its buses are quiet, and has to be as it was overwritten when the
 * next but one begins there, so whatever a driver keeps of an engine that was given up
 * and still writes to is found.  So is a byte written behind a room, by guard bytes at
 * the end of each part's storage.  A fault ends the test program.
 */

#ifndef SMLM_I2C_ENGINE_H
#define SMLM_I2C_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "i2c_cases.h"
#include "smlmicro.h"

enum { I2C_BUSES_MOST = 2 };

/* The storage of each part of the engine that has the buses, by bus. */
extern void	*smlm_i2c_parts[I2C_BUSES_MOST][I2C_PARTS];

/*
 * The host gives the engine up, if there is one, and resets its devices.  What was at
 * the hardware may go on there.
 */
void	smlm_i2c_engine_give_up(void);

/*
 * The next engine, over the entries, one for each bus; the buses are quiet.  Its parts'
 * ready flags are clear.  Each part states an address and a speed, the same on each bus.
 */
void	smlm_i2c_engine_begin(const smlm_device_t entries[], uint32_t buses,
	    const uint32_t addresses[I2C_PARTS], const uint32_t speeds[I2C_PARTS]);

/* Whether the load refuses such parts, whose engine is then gone. */
bool	smlm_i2c_engine_refuses(const smlm_device_t entries[], uint32_t buses,
	    const uint32_t addresses[I2C_PARTS], const uint32_t speeds[I2C_PARTS]);

/* Two parts that state no speed. */
extern const uint32_t	smlm_i2c_slow[I2C_PARTS];

/*
 * What two parts state, in engines that follow one another, and the clock that every
 * exchange of theirs has: the slower whichever is bound first, and nothing of the engine
 * before.
 */
typedef struct {
	uint32_t	speeds[I2C_PARTS];
	uint32_t	clock;
} smlm_i2c_clock_t;
enum { SMLM_I2C_CLOCKS = 6 };
extern const smlm_i2c_clock_t	smlm_i2c_clocks[SMLM_I2C_CLOCKS];

#endif /* !SMLM_I2C_ENGINE_H */
