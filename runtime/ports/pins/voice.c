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
/*
 * How loud the loudest level of the last moments is made, and by which part it is forgotten
 * with each run: in a second, or between two words where a pause is cleaned and does not
 * swell.  A level can be louder by about that part, which has room below 32,768.
 */
typedef struct {
	int32_t	loudest;
	int32_t	forgotten_part;
} loudness_t;

static const loudness_t as_heard = { SMLM_VOICE_LOUDEST, 128 };
static const loudness_t cleaned = { SMLM_VOICE_LOUDEST_CLEANED, 16 };

/* A gain of 1, and the least that a band has, as a pause without any hiss sounds cut out. */
enum { ONE = 256, LEAST = ONE / 20 };
/* A gain that grows has done so after so many levels: a word begins at once, and no click. */
enum { OPENED_AFTER = 8 };
/* Twice the hiss is taken off, as it is often stronger in a run than in the mean. */
enum { HISS_TIMES = 2 };
/*
 * With each run the hiss goes this part of the way down to a quieter one, or up by this part
 * of the most that it can be: without that it would end at the quietest run that there ever
 * was, and what it is thought to be comes back from nothing in some seconds.
 */
enum { HISS_DOWN_PART = 32, HISS_UP_PART = 1024 };

/*
 * The bands from the highest, each an octave but the last, which is all below them: the mean
 * square that each has of white hiss whose mean square is 1 in the samples, in parts squared.
 * It follows from the three filters before: of half the rate, around rest, and of the band.
 */
static const uint16_t white[SMLM_VOICE_BANDS] = { 13183, 4504, 1589, 914 };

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

/* Makes levels of the run that was heard, around what it rests at. */
static void
level_out(smlm_voice_t *voice, int32_t levels[SMLM_VOICE_RUN])
{
	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++) {
		const int16_t *const around = voice->heard + 2 * i;
		const int32_t level = (around[SMLM_HALF_BAND_LEVELS - 1] * PARTS +
		    smlm_half_band_middle(around, 2)) / 2 - voice->rest;

		voice->rest += level / REST_PART;
		levels[i] = level;
	}
}

/*
 * Takes the octave off the levels of window that is the next from above: it is what each has
 * beside what it shares with the two so far apart from it, and what is shared is left.
 * There are fewer levels then, by apart at each side.
 */
static void
split(int32_t window[], uint32_t count, uint32_t apart, int32_t octave[])
{
	for (uint32_t i = 0; i < count; i++) {
		const int32_t shared =
		    (window[i] + 2 * window[i + apart] + window[i + 2 * apart]) / 4;

		octave[i] = window[i + apart] - shared;
		window[i] = shared;
	}
}

static uint64_t
squares_of(const int32_t band[SMLM_VOICE_RUN])
{
	uint64_t squares = 0;

	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++)
		squares += (uint64_t)((int64_t)band[i] * band[i]);
	return (squares);
}

/* The squares that hiss has in a band of a run, where it is as strong as it can be. */
static uint64_t
most_squares(const smlm_voice_t *voice, uint32_t band)
{
	return ((uint64_t)voice->hiss * voice->hiss * white[band] * SMLM_VOICE_RUN);
}

/*
 * Learns from the squares of a band in a run what its hiss is, and answers with the gain for
 * it, which goes up at once and comes down by halves.
 */
static int32_t
gain_for(smlm_voice_t *voice, uint32_t band, uint64_t squares)
{
	const uint64_t most = most_squares(voice, band);
	const int32_t before = voice->gains[band];
	uint64_t hiss = voice->hisses[band];
	int32_t gain;

	if (squares < hiss)
		hiss -= (hiss - squares) / HISS_DOWN_PART;
	else
		hiss += most / HISS_UP_PART;
	voice->hisses[band] = hiss = hiss < most ? hiss : most;
	gain = squares <= HISS_TIMES * hiss ? 0 :
	    ONE - (int32_t)(HISS_TIMES * hiss * ONE / squares);
	if (gain < before)
		gain = (gain + before) / 2;
	return (gain > LEAST ? gain : LEAST);
}

/*
 * Adds a band to the levels, by a gain that goes evenly from one to the other: down over the
 * run, and up over its first levels.
 */
static void
add(int32_t levels[SMLM_VOICE_RUN], const int32_t band[SMLM_VOICE_RUN], int32_t from, int32_t to)
{
	const uint32_t changes = to > from ? OPENED_AFTER : SMLM_VOICE_RUN;
	const int32_t change = (to - from) * (int32_t)(SMLM_VOICE_RUN / changes);
	int32_t gain = from * SMLM_VOICE_RUN;

	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++) {
		if (i < changes)
			gain += change;
		levels[i] += (int32_t)((int64_t)band[i] * gain / (ONE * SMLM_VOICE_RUN));
	}
}

/*
 * Takes the hiss out of a run of levels, which are SMLM_VOICE_AROUND late behind it.  Each
 * split leaves fewer levels around the same run in the middle, so the bands lie on each other:
 * around is how many are left at each side, and none at the lowest band.
 */
static void
clean(smlm_voice_t *voice, int32_t levels[SMLM_VOICE_RUN])
{
	int32_t *const window = voice->window;
	int32_t octave[SMLM_VOICE_RUN + 2 * (SMLM_VOICE_AROUND - 1)];
	int32_t last[2 * SMLM_VOICE_AROUND];
	uint32_t around = SMLM_VOICE_AROUND;

	__builtin_memcpy(window + 2 * SMLM_VOICE_AROUND, levels,
	    SMLM_VOICE_RUN * sizeof(levels[0]));
	__builtin_memcpy(last, window + SMLM_VOICE_RUN, sizeof(last));
	__builtin_memset(levels, 0, SMLM_VOICE_RUN * sizeof(levels[0]));
	for (uint32_t i = 0; i < SMLM_VOICE_BANDS; i++) {
		const bool is_lowest = i == SMLM_VOICE_BANDS - 1;
		const int32_t before = voice->gains[i];
		const int32_t *band = window;

		if (!is_lowest) {
			around -= 1u << i;
			split(window, SMLM_VOICE_RUN + 2 * around, 1u << i, octave);
			band = octave + around;
		}
		voice->gains[i] = gain_for(voice, i, squares_of(band));
		add(levels, band, before, voice->gains[i]);
	}
	__builtin_memcpy(window, last, sizeof(last));
}

static int32_t
loudest_of(const int32_t levels[SMLM_VOICE_RUN])
{
	int32_t loudest = 0;

	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++) {
		const int32_t size = levels[i] < 0 ? -levels[i] : levels[i];

		if (size > loudest)
			loudest = size;
	}
	return (loudest);
}

/* The greatest factor with which the loudest level is not too loud. */
static int32_t
factor_for(int32_t loudest, int32_t wanted, uint32_t greatest)
{
	const int32_t most = (int32_t)greatest * PARTS;
	const int64_t room = (int64_t)wanted * PARTS * PARTS;

	return (room / most < loudest ? (int32_t)(room / loudest) : most);
}

void
smlm_voice_begin(smlm_voice_t *voice, uint32_t greatest, uint32_t hiss)
{
	*voice = (smlm_voice_t){ .factor = (int32_t)greatest * PARTS, .hiss = hiss };
	for (uint32_t i = 0; i < SMLM_VOICE_BANDS; i++)
		voice->hisses[i] = most_squares(voice, i);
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
	int32_t *const next = voice->levels[1 - voice->waiting];
	const int32_t before = voice->factor;
	const bool hisses = voice->hiss > 0;
	const loudness_t *const loudness = hisses ? &cleaned : &as_heard;
	int32_t loudest;

	hear(voice, heard);
	voice->waiting = 1 - voice->waiting;
	level_out(voice, next);
	__builtin_memmove(voice->heard, voice->heard + 2 * SMLM_VOICE_RUN,
	    SMLM_VOICE_BEFORE * sizeof(voice->heard[0]));
	if (hisses)
		clean(voice, next);
	loudest = loudest_of(next);
	voice->loudest -= voice->loudest / loudness->forgotten_part;
	if (loudest > voice->loudest)
		voice->loudest = loudest;
	voice->factor = factor_for(voice->loudest, loudness->loudest, greatest);
	for (uint32_t i = 0; i < SMLM_VOICE_RUN; i++) {
		const int32_t factor = before + (voice->factor - before) *
		    (int32_t)(i + 1) / SMLM_VOICE_RUN;

		said[i] = (int16_t)((int64_t)made[i] * factor / (PARTS * PARTS));
	}
}
