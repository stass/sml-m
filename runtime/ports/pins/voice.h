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
 * Where the hardware hisses, the hiss is taken out.  The levels are four bands that add up to
 * them, and a band is turned down by the share that hiss has of it in a run, so that what is
 * much stronger than its hiss stays whole.  How strong it is is learned from the quietest
 * moments, and is never more than what the port states, so nothing that is louder is learned
 * as hiss, neither a steady tone nor a voice.  The levels come SMLM_VOICE_AROUND of them
 * later for it.  A port that states no hiss has its levels as they are.
 *
 * Then the levels are multiplied by a factor, the port's greatest or a smaller one, with
 * which the loudest level of the last moments stays at SMLM_VOICE_LOUDEST, or at
 * SMLM_VOICE_LOUDEST_CLEANED.  What is made is the run before the one that was heard, so that
 * the factor has come down, evenly over a run, before a louder one begins: no level is ever
 * held at an end of the scale.  It comes back by two thirds in a second, or where the hiss is
 * taken out and a pause does not swell, in an eighth of one.  So a recording begins with a run of 0
 * and ends a run early.
 */

#ifndef SMLM_VOICE_H
#define	SMLM_VOICE_H

#include <stdbool.h>
#include <stdint.h>

/* The levels that are made at once, of twice as many samples: 8 ms. */
#define	SMLM_VOICE_RUN			64
#define	SMLM_VOICE_LOUDEST		(32768 * 3 / 4)
#define	SMLM_VOICE_LOUDEST_CLEANED	29000
#define	SMLM_VOICE_GREATEST_FACTOR	1024

/* The samples that a level's filter looks at beside the two that it is for. */
#define	SMLM_VOICE_BEFORE		13

/* The bands, and the levels at each side of a run that it takes to tell them apart. */
#define	SMLM_VOICE_BANDS		4
#define	SMLM_VOICE_AROUND		7

/* Where a recording is between two runs.  A part is SMLM_HALF_BAND_PARTS of a level. */
typedef struct smlm_voice {
	bool		has_begun;	/* rest is known */
	int32_t		rest;		/* what is taken off, in parts */
	int32_t		loudest;	/* of the last moments, in parts */
	int32_t		factor;		/* with which the last run ended, in parts of 1 */
	uint32_t	waiting;	/* which of the two runs was not made yet */
	int32_t		levels[2][SMLM_VOICE_RUN];	/* in parts */
	uint32_t	hiss;		/* what the port states */
	uint64_t	hisses[SMLM_VOICE_BANDS];	/* as learned: the sum of a run's squares */
	int32_t		gains[SMLM_VOICE_BANDS];	/* with which the last run ended */
	/* The last levels, and behind them room for a run. */
	int32_t		window[2 * SMLM_VOICE_AROUND + SMLM_VOICE_RUN];
	/* The last samples, and behind them room for a run. */
	int16_t		heard[SMLM_VOICE_BEFORE + 2 * SMLM_VOICE_RUN];
} smlm_voice_t;

/*
 * Begins a recording.  hiss is how strong the hardware's own can be in the samples at the
 * most, the root of its mean square, as if it were white: at most 32,767, and 0 is none.
 */
void	smlm_voice_begin(smlm_voice_t *voice, uint32_t greatest, uint32_t hiss);

/*
 * Hears a run and makes said of the one before, by a factor of at most greatest, which is
 * 1 to SMLM_VOICE_GREATEST_FACTOR.
 */
void	smlm_voice_make(smlm_voice_t *voice, uint32_t greatest,
	    const int16_t heard[2 * SMLM_VOICE_RUN], int16_t said[SMLM_VOICE_RUN]);

#endif /* !SMLM_VOICE_H */
