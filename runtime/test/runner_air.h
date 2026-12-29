/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A sensor of the air on the runners' I2C bus, which plays a BME280 as far as its maker's
 * sheet (BST-BME280-DS001, revision 1.24) says how one answers.  It is a part that a test
 * made up, and nothing here was read from a real one.
 *
 * It has registers of a byte, which a write puts and a reply comes from.  A write of one of
 * the two forced modes to its control measures the next of its airs, round and round, by
 * the settings that were there, and lets it sleep; what they skip is the count that stands
 * for nothing, and a filter gives the middle of a count and the one before.  Its word for a
 * reset takes all but the trimming values back.
 */

#ifndef SMLM_RUNNER_AIR_H
#define SMLM_RUNNER_AIR_H

#include <stdint.h>

enum { RUNNER_AIR_ADDRESS = 0x76 };

void	runner_air_power_on(void);

/* One whole exchange: the bytes sent, and the wanted bytes of the reply. */
void	runner_air_exchange(const uint8_t *sent, uint32_t count,
	    uint8_t *reply, uint32_t wanted);

#endif /* !SMLM_RUNNER_AIR_H */
