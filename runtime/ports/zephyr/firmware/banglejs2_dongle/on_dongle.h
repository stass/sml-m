/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the watch's ready-made firmware has beside it on an nRF52840 Dongle: a hand on
 * the button, since nobody is near, and measures of the radio's controller and of the
 * converter, which the console says.  The first stage stands for the loader of the
 * watch's maker, and goes back to the Dongle's own loader where the starts load nothing.
 */

#ifndef SMLM_BANGLEJS2_ON_DONGLE_H
#define	SMLM_BANGLEJS2_ON_DONGLE_H

#include <stdbool.h>
#include <stdint.h>

#include "../banglejs2_rehearsal/rehearsal.h"

/* Bounds of the ways back that need no hand. */
enum {
	/* The starts that end in the Dongle's loader when no loaded program ran in them. */
	SMLM_ON_DONGLE_STARTS = 8,
	/*
	 * And how long a start lasts that nothing ended before, whatever it is: longer than
	 * a load start and than a loaded program's run.
	 */
	SMLM_ON_DONGLE_MOST_MS = 300000,
};

/*
 * Of the console's archive, whose header has the runtime's own beside it: the rows of
 * this start's table that are the console's, two in a load start and one behind a load,
 * and whether it is a load start.
 */
uint32_t	smlm_radio_console_rows(void);
bool		smlm_radio_console_takes(void);

/* Says on the console a line of what was measured, each time the next, if anybody listens. */
void	smlm_on_dongle_say(void);

#endif /* !SMLM_BANGLEJS2_ON_DONGLE_H */
