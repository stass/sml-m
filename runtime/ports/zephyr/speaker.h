/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The speaker of a board (speaker.c) and its entry in the board's table, whose name on
 * every board is SPEAKER: an amplifier that takes I2S, and the loudspeaker behind it.  The
 * board's board.h states the three pads, the runs of zeros in which the amplifier wakes,
 * and the greatest level that the loudspeaker is ever given.  Only a firmware with the
 * speaker's driver, SMLM_ZEPHYR_SPEAKER, has the entry.
 */

#ifndef SMLM_ZEPHYR_SPEAKER_H
#define	SMLM_ZEPHYR_SPEAKER_H

#ifdef SMLM_ZEPHYR_SPEAKER

#include "board.h"
#include "samples.h"

extern const smlm_samples_port_t	smlm_zephyr_speaker_port;
extern smlm_ready_t	smlm_zephyr_speaker_ready;

/* Whether the hardware has no run, and so reads no memory. */
bool	smlm_zephyr_speaker_quiet(void);

/* What makes a speaker of the pads that the board's board.h names: its unit, and its entry. */
#define	SMLM_ZEPHYR_SPEAKER_UNIT					\
	{ .pins = (const uint16_t[]){ SMLM_ZEPHYR_SPEAKER_CLOCK,	\
	    SMLM_ZEPHYR_SPEAKER_WORD, SMLM_ZEPHYR_SPEAKER_DATA },	\
	    .pin_count = 3 }
#define	SMLM_ZEPHYR_SPEAKER_ENTRY(in)					\
	SMLM_SAMPLES_ENTRY((in), "SPEAKER", &smlm_zephyr_speaker_port,	\
	    &smlm_zephyr_speaker_ready),

#else

#define	SMLM_ZEPHYR_SPEAKER_UNIT	{ .pin_count = 0 }
#define	SMLM_ZEPHYR_SPEAKER_ENTRY(in)

#endif /* SMLM_ZEPHYR_SPEAKER */

#endif /* !SMLM_ZEPHYR_SPEAKER_H */
