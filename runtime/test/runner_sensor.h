/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' part with registers on an I2C bus, which an image asks for by the
 * address RUNNER_SENSOR_ADDRESS.  It plays an MPU6050 as far as its maker's map of
 * registers (RM-MPU-6000A-00, revision 4.2) says how one answers: the first byte sent
 * to it is the number of a register, those behind it go into the registers from there
 * on, and a reply comes from there on.  It is a part that a test made up, and nothing
 * here was read from a real one.
 *
 *	- Every register is 0 but the identity 0x75, which is 0x68, and the power
 *	  0x6b, which is 0x40, asleep.  A power byte with the bit 0x80 puts them back
 *	  so.
 *	- Awake, each reply from register 0x3b on is the next of its pulls, round and
 *	  round, in the counts of the range that 0x1c states, or what a write put
 *	  there since the last one, which a real part would not take; asleep, it is
 *	  zeros.
 *
 * A write from register RUNNER_FATES on, which the part does not have, says what
 * becomes of the exchanges behind it, a byte for each, and the last one for all that
 * follow.  Such a write always succeeds itself, once the bus takes it.
 *
 * It prints the lines of the devices that lend (runner_streams.h) and signals
 * wherever a further attempt can come to something.  A reset of the device drops its
 * exchange, and the part keeps its registers and the fates that it was told.
 */

#ifndef SMLM_RUNNER_SENSOR_H
#define SMLM_RUNNER_SENSOR_H

#include "runner_devices.h"
#include "smlmicro.h"

enum { RUNNER_SENSOR_ADDRESS = 0x68, RUNNER_FATES = 0xf0 };

enum {
	FATE_WHOLE,		/* its reply is there at once */
	FATE_NO_ANSWER,		/* the part does not acknowledge */
	FATE_TIMEOUT,		/* no end in time, and the bus busy a while on */
	FATE_BUS_FAILED,
	FATE_LATE,		/* a reply that some looks do not find yet */
	FATE_STUCK		/* a timeout, and the bus of no use from then on */
};

/* The kind's scopes, in the order of its operations' names. */
extern const smlm_scope_t runner_sensor_scopes[];

/* The state of the image's one such part, held by the device that held is. */
void	*runner_sensor_of(const runner_device_state_t *held);

/* The device's reset. */
void	 runner_sensor_reset(void *state, uint32_t end);

#endif /* !SMLM_RUNNER_SENSOR_H */
