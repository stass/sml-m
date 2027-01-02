/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A sensor of the magnetic field on the runners' I2C bus, which plays the magnetometer of an
 * LSM303AGR as far as its maker's sheet (DocID027765, revision 11) says how one answers.  It
 * is in one part with the sensor of runner_motion.h, and has an address of its own.
 *
 *	- The first byte sent is the number of a register, whose bit 0x80 has the part go on
 *	  to the next register with each byte; without it every byte is of the one register.
 *	- Before each exchange that begins at the numbers of the axes or runs into them the
 *	  part measured once more, where it was told to measure on and on, and compensates
 *	  its temperature.  Its numbers are then those of the field that a program wrote into
 *	  their registers, or else those that runner_motion_tilts() stated beside the last
 *	  pulls that were measured.
 *	- Idle, as it is when it gets its power, it measures nothing, and its numbers stay.
 *
 * A measurement takes no time here and has no noise and no error of the part's own, so the
 * settings for these keep what they are told and do nothing.  A register that a real part
 * lets nobody write takes what a test writes, such as another identity.
 */

#ifndef SMLM_RUNNER_FIELD_H
#define SMLM_RUNNER_FIELD_H

#include <stdint.h>

enum { RUNNER_FIELD_ADDRESS = 0x1e };

void	runner_field_power_on(void);

/* One whole exchange: the bytes sent, and the wanted bytes of the reply. */
void	runner_field_exchange(const uint8_t *sent, uint32_t count,
	    uint8_t *reply, uint32_t wanted);

#endif /* !SMLM_RUNNER_FIELD_H */
