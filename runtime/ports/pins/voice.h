/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a microphone hears, made ready to be recorded as speech: half as many levels as it
 * has samples, around 0, and as loud as they can be.
 *
 * A recording has one level for each two samples that the microphone gives, behind the
 * filter of half_band.h.  Of what is below some 350 hertz little is left: the level at
 * which the hardware rests, a breath, a hand on the board, and what a small loudspeaker
 * cannot play.
 *
 * Then the levels are multiplied by a factor, the port's greatest or a smaller one, with
 * which the loudest level of the last moments stays at SMLM_VOICE_LOUDEST.  What is made is
 * the run before the one that was heard, so that the factor has come down, evenly over a
 * run, before a louder one begins: no level is ever held at an end of the scale.  It comes
 * back in about a second.  So a recording begins with a run of 0 and ends a run early.
 */

#ifndef SMLM_VOICE_H
#define	SMLM_VOICE_H

#include <stdbool.h>
#include <stdint.h>

/* The levels that are made at once, of twice as many samples: 8 ms. */
#define	SMLM_VOICE_RUN			64
#define	SMLM_VOICE_LOUDEST		(32768 * 3 / 4)

/* The samples that a level's filter looks at beside the two that it is for. */
#define	SMLM_VOICE_BEFORE		13

/* Where a recording is between two runs.  A part is SMLM_HALF_BAND_PARTS of a level. */
typedef struct smlm_voice {
	bool		has_begun;	/* rest is known */
	int32_t		rest;		/* what is taken off, in parts */
	int32_t		loudest;	/* of the last moments, in parts */
	int32_t		factor;		/* with which the last run ended, in parts of 1 */
	uint32_t	waiting;	/* which of the two runs was not made yet */
	int32_t		levels[2][SMLM_VOICE_RUN];	/* in parts */
	/* The last samples, and behind them room for a run. */
	int16_t		heard[SMLM_VOICE_BEFORE + 2 * SMLM_VOICE_RUN];
} smlm_voice_t;

/* Begins a recording. */
void	smlm_voice_begin(smlm_voice_t *voice, uint32_t greatest);

/*
 * Hears a run and makes said of the one before, by a factor of at most greatest, which is
 * 1 to 255.
 */
void	smlm_voice_make(smlm_voice_t *voice, uint32_t greatest,
	    const int16_t heard[2 * SMLM_VOICE_RUN], int16_t said[SMLM_VOICE_RUN]);

#endif /* !SMLM_VOICE_H */
