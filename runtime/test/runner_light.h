/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A sensor of light on the runners' I2C bus, which plays a VEML7700 as far as its maker's
 * sheet (84286, revision 1.8) says how one answers.  It is a part that a test made up, and
 * nothing here was read from a real one.
 *
 * It has registers of 16 bits, the low byte first.  Once it is told to go on, it counts the
 * next of its lights, round and round, by the settings that it is told then; told new ones
 * while it is on, it still has the count of the old ones.  A count takes no time here.
 */

#ifndef SMLM_RUNNER_LIGHT_H
#define SMLM_RUNNER_LIGHT_H

#include <stdint.h>

enum { RUNNER_LIGHT_ADDRESS = 0x10 };

void	runner_light_power_on(void);

/* One whole exchange: the bytes sent, and the wanted bytes of the reply. */
void	runner_light_exchange(const uint8_t *sent, uint32_t count,
	    uint8_t *reply, uint32_t wanted);

#endif /* !SMLM_RUNNER_LIGHT_H */
