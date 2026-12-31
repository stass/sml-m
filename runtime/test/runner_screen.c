/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The chips of the runners' screens: see runner_screen.h. */

#include "runner_screen.h"
#include "ssd1306.h"

static smlm_ssd1306_t	screens[RUNNER_SCREENS];

void
runner_screen_power_on(uint32_t which)
{
	smlm_ssd1306_power_on(&screens[which]);
}

void
runner_screen_exchange(uint32_t which, const uint8_t *sent, uint32_t count,
    uint8_t *reply, uint32_t wanted)
{
	smlm_ssd1306_t *const s = &screens[which];

	if (count == 3 && sent[0] == RUNNER_GLASS) {
		const uint32_t page = sent[1] % SMLM_SSD1306_PAGES, column = sent[2];

		for (uint32_t i = 0; i < wanted; i++)
			reply[i] = smlm_ssd1306_glass(s, page,
			    (column + i) % SMLM_SSD1306_COLUMNS);
		return;
	}
	if (count > 0 && sent[0] == RUNNER_POWER_CUT) {
		runner_screen_power_on(which);
		/* It is asked for its status, and is sent nothing. */
		count = 0;
	}
	smlm_ssd1306_exchange(s, sent, count, reply, wanted);
}
