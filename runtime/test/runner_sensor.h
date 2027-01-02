/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' part on an I2C bus that keeps what it is told, which an image asks for by
 * its address.  At the addresses of RUNNER_SCREEN_ADDRESS and the next it is a screen,
 * whose chip is runner_screen.h's.
 * At RUNNER_AIR_ADDRESS it is a sensor of the air (runner_air.h).
 * At RUNNER_LIGHT_ADDRESS it is a sensor of light (runner_light.h).
 * At RUNNER_MOTION_ADDRESS it is the motion sensor of a micro:bit (runner_motion.h), and at
 * RUNNER_FIELD_ADDRESS that of the magnetic field beside it (runner_field.h).
 * At RUNNER_LCD_ADDRESS it is a display of characters (runner_lcd.h).
 * At RUNNER_SENSOR_ADDRESS it plays an MPU6050 as far as its maker's map of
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
 * A write from register RUNNER_FATES on, which no library writes to, says what
 * becomes of the exchanges behind it, a byte for each, and the last one for all that
 * follow.  Such a write always succeeds itself, once the bus takes it.  Of an exchange
 * that fails a sensor takes nothing, and a screen or a display all but the last byte.
 *
 * It prints the lines of the devices that lend (runner_streams.h) and signals
 * wherever a further attempt can come to something.  A reset of the device drops its
 * exchange, and the part keeps what it holds and the fates that it was told.
 */

#ifndef SMLM_RUNNER_SENSOR_H
#define SMLM_RUNNER_SENSOR_H

#include "runner_devices.h"
#include "smlmicro.h"

enum {
	RUNNER_SCREEN_ADDRESS = 0x3c,
	RUNNER_SENSOR_ADDRESS = 0x68,
	RUNNER_FATES = 0xf0
};

enum {
	FATE_WHOLE,		/* its reply is there at once */
	FATE_NO_ANSWER,		/* the part does not acknowledge */
	FATE_TIMEOUT,		/* no end in time, and the bus busy a while on */
	FATE_BUS_FAILED,
	FATE_LATE,		/* a reply that some looks do not find yet */
	FATE_STUCK,		/* a timeout, and the bus of no use from then on */
	FATE_ONES,		/* a reply of ones, as of a part that gives none */
	FATE_POWER_CUT,		/* whole, and then the part loses its power and has it back */
	FATE_WHOLES = 0x80	/* with a count in the low bits, so many whole ones */
};

/* What becomes of the next exchanges, as a test told it. */
typedef struct {
	uint8_t		told[32];
	uint32_t	count;
	uint32_t	met;
} runner_fates_t;

void		runner_fates_told(runner_fates_t *fates, const uint8_t *told,
		    uint32_t count);
uint32_t	runner_next_fate(runner_fates_t *fates);

/* The kind's scopes, in the order of its operations' names. */
extern const smlm_scope_t runner_sensor_scopes[];

/*
 * Whether a part of the address is one of these; and its state, held by the device that
 * held is.  An image has one of each address.
 */
bool	 runner_is_sensor(uint32_t address);
void	*runner_sensor_of(const runner_device_state_t *held, uint32_t address);

/* The device's reset. */
void	 runner_sensor_reset(void *state, uint32_t end);

#endif /* !SMLM_RUNNER_SENSOR_H */
