/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A light on an output pin: light.h.
 */

#include "light.h"

void
smlm_page_light_set(smlm_page_light_t *light, bool high, uint64_t now)
{
	if (light->high)
		light->lit += now - light->changed;
	light->changed = now;
	light->high = high;
}

double
smlm_page_light_share(smlm_page_light_t *light, uint64_t now)
{
	const uint64_t span = now - light->began;
	double share;

	smlm_page_light_set(light, light->high, now);
	if (span == 0)
		share = light->high ? 1 : 0;
	else
		share = (double)light->lit / (double)span;
	light->began = now;
	light->lit = 0;
	return (share);
}
