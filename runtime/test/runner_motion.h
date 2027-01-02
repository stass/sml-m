/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A sensor of motion on the runners' I2C bus, which plays the accelerometer of an LSM303AGR
 * as far as its maker's sheet (DocID027765, revision 11) says how one answers.  It is a part
 * that a test made up, and nothing here was read from a real one.
 *
 *	- The first byte sent is the number of a register, whose bit 0x80 has the part go on
 *	  to the next register with each byte; without it every byte is of the one register.
 *	- Before each exchange that begins at the numbers of the axes or runs into them the
 *	  part measured once more: the next of its six pulls, round and round, or what
 *	  runner_motion_tilts() stated, by its settings.
 *	  The range, the resolution, the order of the bytes, the filter that takes the earth's
 *	  pull away and each axis that is left out are told in its numbers.
 *	- A measurement leaves an axis as it is while only the low byte of its number was
 *	  read, where the settings ask for that.
 *	- Six bytes written into the numbers of the axes at once are no numbers but the pulls
 *	  themselves, in the counts of the finest form and the range of 2 g: they are measured
 *	  from then on.
 *	- Asleep it measures nothing.  Its numbers are zeros when it gets its power, which the
 *	  sheet does not say.
 *
 * A measurement takes no time here, and the first ones are as right as those behind them.
 * The part has no queue and no slower pace at rest: the registers that ask for them keep
 * what they are told and do nothing.  A register that a real part lets nobody write takes
 * what a test writes, such as another identity.
 */

#ifndef SMLM_RUNNER_MOTION_H
#define SMLM_RUNNER_MOTION_H

#include <stdbool.h>
#include <stdint.h>

enum { RUNNER_MOTION_ADDRESS = 0x19 };

/*
 * States how a hand tilts the part, for a run that plays a program:
 *
 *	COUNT:X,Y[/COUNT:X,Y]...
 *
 * For COUNT measurements, at most 99999, the first two axes are pulled by X and Y, in
 * thousandths of g from -1999 to 1999, and the third as in a part that lies flat; the last
 * pulls stay.  A start of the library lsm303agr is one measurement and each reading
 * another.  For a part in another position, and in a magnetic field, a tilt is
 *
 *	COUNT:X,Y,Z,FIELD_X,FIELD_Y,FIELD_Z
 *
 * with the third pull too and the field along each axis, in the counts of the part that
 * runner_field.h plays.  False, and of no use, where the text is not of this form or has
 * more than 64 pulls.
 */
bool	runner_motion_tilts(const char *text);

/* The field that was stated beside the pulls of the last measurement, or none: three counts. */
const int16_t	*runner_motion_field(void);

void	runner_motion_power_on(void);

/* One whole exchange: the bytes sent, and the wanted bytes of the reply. */
void	runner_motion_exchange(const uint8_t *sent, uint32_t count,
	    uint8_t *reply, uint32_t wanted);

#endif /* !SMLM_RUNNER_MOTION_H */
