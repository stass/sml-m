/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio of a drawn board for messages and for voices: the two devices of every port
 * (ports/bluetooth/messages_device.h), and the air with one other board of their group, which
 * is a parrot: it says each text again on its own, and each voice once it is over (parrot.h).
 * A text is out for as long as its repeats take, and a block of a
 * voice for its part of time.  Nothing is lost on the way.
 */

#ifndef SMLM_PAGE_AIR_H
#define	SMLM_PAGE_AIR_H

#include "clockwork.h"
#include "messages_device.h"
#include "smlm_page.h"

extern smlm_ready_t			smlm_page_messages_ready;
extern smlm_ready_t			smlm_page_voices_ready;
extern const smlm_page_clockwork_t	smlm_page_air_clockwork;
smlm_device_configure_t			smlm_page_messages_configure;
smlm_device_configure_t			smlm_page_voices_configure;

/* What the other board does, which is one for texts and for voices. */
smlm_page_other_t	smlm_page_air_other(void);

/* The two entries of the unit in. */
#define	SMLM_PAGE_AIR_ENTRIES(in, printed)				\
	SMLM_MESSAGES_DEVICE_ENTRY(in, printed,				\
	    smlm_page_messages_configure, &smlm_page_messages_ready),	\
	SMLM_VOICE_MESSAGES_DEVICE_ENTRY(in, printed,			\
	    smlm_page_voices_configure, &smlm_page_voices_ready),

#endif /* !SMLM_PAGE_AIR_H */
