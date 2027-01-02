/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The one filter between sound at 16,000 samples a second and speech at 8,000, a half-band
 * of 15 places: what it weakens above 4,000 hertz is what it lets by below.  From 5,000 on
 * it leaves 1 part in 44 at the most, and up to 3,000 it changes nothing by more than that.
 */

#ifndef SMLM_HALF_BAND_H
#define	SMLM_HALF_BAND_H

#include <stdint.h>

/* Of these parts is what the filter answers. */
#define	SMLM_HALF_BAND_PARTS	256
/* The levels that it looks at on both sides together. */
#define	SMLM_HALF_BAND_LEVELS	8

/*
 * The level in the middle of eight, each stride places behind the one before, where they
 * have no level: between the fourth and the fifth.  It can be nearly twice as great as the
 * greatest of them.
 */
int32_t	smlm_half_band_middle(const int16_t levels[], uint32_t stride);

#endif /* !SMLM_HALF_BAND_H */
