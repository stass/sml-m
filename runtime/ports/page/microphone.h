/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The microphone of a drawn board: the hardware below the driver of samples_input.h, in a room
 * of the page's own.  The room is quiet, a hand can clap in it, and while a program records a
 * made-up voice speaks (greeting.h), from its beginning with each recording.  Nothing that the
 * visitor's computer hears comes here.
 */

#ifndef SMLM_PAGE_MICROPHONE_H
#define	SMLM_PAGE_MICROPHONE_H

#include <stdbool.h>

#include "clockwork.h"
#include "samples_input.h"

extern const smlm_samples_source_t	smlm_page_microphone;
extern smlm_ready_t			smlm_page_microphone_ready;
extern const smlm_page_clockwork_t	smlm_page_microphone_clockwork;

/* A hand claps.  A board whose microphone is off hears nothing of it. */
void	smlm_page_microphone_clap(void);

/* Whether the microphone is on. */
bool	smlm_page_microphone_listens(void);

#endif /* !SMLM_PAGE_MICROPHONE_H */
