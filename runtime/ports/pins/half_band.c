/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <stdint.h>

#include "half_band.h"

/*
 * What the levels at each distance from the middle count, the next ones first, in parts of
 * WHOLE: those that leave the least of what is from 5,000 to 8,000 hertz.
 */
enum { WHOLE = 8192, NEXT = 5214, SECOND = -1462, THIRD = 630, LAST = -286 };

static_assert(2 * (NEXT + SECOND + THIRD + LAST) == WHOLE, "a level that stays is kept");

int32_t
smlm_half_band_middle(const int16_t levels[], uint32_t stride)
{
	const int32_t sum = NEXT * (levels[3 * stride] + levels[4 * stride]) +
	    SECOND * (levels[2 * stride] + levels[5 * stride]) +
	    THIRD * (levels[stride] + levels[6 * stride]) +
	    LAST * (levels[0] + levels[7 * stride]);

	return (sum / (WHOLE / SMLM_HALF_BAND_PARTS));
}
