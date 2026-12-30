/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The checksum of a snapshot's records and of an app's code, which the writer in
 * the runtime and the reader on a computer both take.
 */

#ifndef SMLM_SNAPSHOT_H
#define SMLM_SNAPSHOT_H

#include <stddef.h>
#include <stdint.h>

#include "smlm_snapshot.h"

/*
 * The checksum of the size bytes at bytes, at any address, in one step for each
 * four of them.  Two runs of one size that differ within four such bytes never
 * have the same.
 */
static inline uint32_t
smlm_snapshot_sum(const uint8_t *bytes, size_t size)
{
	uint32_t sum = SMLM_SNAPSHOT_SUM_START;
	size_t some;

	for (size_t at = 0; at < size; at += some) {
		some = size - at < sizeof(sum) ? size - at : sizeof(sum);
		sum ^= (uint32_t)smlm_snapshot_get_le(bytes + at, some);
		sum *= SMLM_SNAPSHOT_SUM_FACTOR;
		sum = sum << SMLM_SNAPSHOT_SUM_TURN |
		    sum >> (32 - SMLM_SNAPSHOT_SUM_TURN);
	}
	return (sum);
}

#endif /* !SMLM_SNAPSHOT_H */
