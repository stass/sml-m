/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A light on an output pin, as an eye sees it: how bright it was is the share of a
 * span of time in which its pin was high.  It has no clock of its own.
 */

#ifndef SMLM_PAGE_LIGHT_H
#define	SMLM_PAGE_LIGHT_H

#include <stdint.h>

/* A light of null bytes is dark since time 0. */
typedef struct smlm_page_light {
	uint64_t	began;		/* the span */
	uint64_t	changed;	/* the last call, in the span */
	uint64_t	lit;		/* before that, in the span */
	bool		high;
} smlm_page_light_t;

/* The pin's level is high, or is not, from now on. */
void	smlm_page_light_set(smlm_page_light_t *light, bool high, uint64_t now);

/*
 * The share of the span that ends now, from 0 to 1, in which the pin was high; of a
 * span of no time, whether it is high.  The next span begins.
 */
double	smlm_page_light_share(smlm_page_light_t *light, uint64_t now);

#endif /* !SMLM_PAGE_LIGHT_H */
