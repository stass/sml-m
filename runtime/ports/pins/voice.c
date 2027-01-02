/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "half_band.h"
#include "voice.h"

/* Everything between the samples and the levels that are made is in parts of these. */
enum { PARTS = SMLM_HALF_BAND_PARTS };
/* rest goes this part of the way to each level: 350 hertz at 8,000 of them a second. */
enum { REST_PART = 4 };
/* The loudest level is forgotten by this part with each run. */
enum { FORGOTTEN_PART = 128 };

/* Takes the run behind the last samples, before which the first one was heard for long. */
static void
hear(smlm_voice_t *voice, const int16_t heard[2 * SMLM_VOICE_RUN])
{
	int16_t *const window = voice->heard;

	__builtin_memcpy(window + SMLM_VOICE_BEFORE, heard,
	    2 * SMLM_VOICE_RUN * sizeof(window[0]));
	if (voice->has_begun)
		return;
	for (uint32_t i = 0; i < SMLM_VOICE_BEFORE; i++)
		window[i] = heard[0];
	voice->rest = heard[0] * PARTS;
	voice->has_begun = true;
}

/* Makes levels of the run that was heard, around what it rests at: the loudest's size. */
static int32_t
level_out(smlm_voice_t *voice, int32_t levels[SMLM_VOICE_RUN])
{
	int32_t loudest = 0;

	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++) {
		const int16_t *const around = voice->heard + 2 * i;
		const int32_t level = (around[SMLM_HALF_BAND_LEVELS - 1] * PARTS +
		    smlm_half_band_middle(around, 2)) / 2 - voice->rest;
		const int32_t size = level < 0 ? -level : level;

		voice->rest += level / REST_PART;
		levels[i] = level;
		if (size > loudest)
			loudest = size;
	}
	return (loudest);
}

/* The greatest factor with which the loudest level is not too loud. */
static int32_t
factor_for(int32_t loudest, uint32_t greatest)
{
	const int32_t most = (int32_t)greatest * PARTS;
	const int64_t room = (int64_t)SMLM_VOICE_LOUDEST * PARTS * PARTS;

	return (room / most < loudest ? (int32_t)(room / loudest) : most);
}

void
smlm_voice_begin(smlm_voice_t *voice, uint32_t greatest)
{
	*voice = (smlm_voice_t){ .factor = (int32_t)greatest * PARTS };
}

/*
 * The factor of a run goes from one that is small enough for it to one that is small enough
 * for it, but for what the loudest was forgotten by meanwhile, and for the next.
 */
void
smlm_voice_make(smlm_voice_t *voice, uint32_t greatest,
    const int16_t heard[2 * SMLM_VOICE_RUN], int16_t said[SMLM_VOICE_RUN])
{
	const int32_t *const made = voice->levels[voice->waiting];
	const int32_t before = voice->factor;
	int32_t loudest;

	hear(voice, heard);
	voice->waiting = 1 - voice->waiting;
	loudest = level_out(voice, voice->levels[voice->waiting]);
	__builtin_memmove(voice->heard, voice->heard + 2 * SMLM_VOICE_RUN,
	    SMLM_VOICE_BEFORE * sizeof(voice->heard[0]));
	voice->loudest -= voice->loudest / FORGOTTEN_PART;
	if (loudest > voice->loudest)
		voice->loudest = loudest;
	voice->factor = factor_for(voice->loudest, greatest);
	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++) {
		const int32_t factor = before + (voice->factor - before) *
		    (int32_t)(i + 1) / SMLM_VOICE_RUN;

		said[i] = (int16_t)((int64_t)made[i] * factor / (PARTS * PARTS));
	}
}
