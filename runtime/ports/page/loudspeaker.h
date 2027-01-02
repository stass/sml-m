/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The loudspeaker of a drawn board: the hardware below the driver of samples.h.  It plays each
 * run in the time that a board takes for it, one behind the other, and keeps the levels for
 * whoever draws the board.
 */

#ifndef SMLM_PAGE_LOUDSPEAKER_H
#define	SMLM_PAGE_LOUDSPEAKER_H

#include "clockwork.h"
#include "samples.h"
#include "smlm_page.h"

extern const smlm_samples_port_t	smlm_page_loudspeaker;
extern smlm_ready_t			smlm_page_loudspeaker_ready;
extern const smlm_page_clockwork_t	smlm_page_loudspeaker_clockwork;

/*
 * Takes the levels that it played since the last call, SMLM_SAMPLES_A_SECOND of them for a
 * second, and gives their count.  They stand at *levels until time goes on.  Of more than
 * SMLM_PAGE_LOUDSPEAKER_LEVELS the later ones are gone.
 */
uint32_t	smlm_page_loudspeaker_take(const int16_t **levels);

#endif /* !SMLM_PAGE_LOUDSPEAKER_H */
