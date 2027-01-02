/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the tests of the denser codec of recorded speech say to it: a voice, and sounds at
 * the ends of what it bears.  They are computed, so that another codec outside the tree can
 * be given the same.
 */

#ifndef SPEECH_GSM_SOUNDS_H
#define	SPEECH_GSM_SOUNDS_H

#include <stddef.h>
#include <stdint.h>

enum {
	SMLM_GSM_SOUNDS_VOICE = 6,	/* the first blocks, which are a voice */
	SMLM_GSM_SOUNDS_BLOCKS = 17,
	SMLM_GSM_SOUNDS_STRANGE = 9,	/* blocks of a stranger */
	SMLM_GSM_SOUNDS_SAMPLES = 320,	/* of a block */
	SMLM_GSM_SOUNDS_BYTES = 65
};

/* A number drawn for the place at. */
static inline uint32_t
smlm_gsm_drawn(uint32_t at)
{
	uint32_t x = at * 0x9E3779B9u + 0x7F4A7C15u;

	x = (x ^ x >> 16) * 0x85EBCA6Bu;
	x = (x ^ x >> 13) * 0xC2B2AE35u;
	return (x ^ x >> 16);
}

/* A level that goes from -most to most and back in so many samples. */
static inline int32_t
smlm_gsm_swing(size_t at, size_t length, int32_t most)
{
	int32_t in = (int32_t)(at % length), half = (int32_t)length / 2;
	int32_t way = in < half ? in : (int32_t)length - in;

	return (2 * most * way / half - most);
}

/* Arcs up and down by turns, each of so many samples and as high as most: nearly a sine. */
static inline int32_t
smlm_gsm_arcs(size_t at, size_t length, int32_t most)
{
	int32_t in = (int32_t)(at % length), left = (int32_t)length - in;
	int32_t level = 4 * in * left * most / (int32_t)(length * length);

	return (at / length % 2 == 0 ? level : -level);
}

/* A voice: a pitch of some 110 hertz whose beats fade, loud and quiet by turns. */
static inline int32_t
smlm_gsm_voice(size_t at)
{
	int32_t left = 72 - (int32_t)(at % 73);
	int32_t sum = smlm_gsm_swing(at, 15, 9000) + smlm_gsm_swing(at, 6, 4000) +
	    smlm_gsm_swing(at, 37, 5000);

	return (sum * left / 72 * (int32_t)(200 + at % 900) / 1100);
}

/* The sample at a place of all blocks. */
static inline int16_t
smlm_gsm_sound(size_t at)
{
	size_t block = at / SMLM_GSM_SOUNDS_SAMPLES;
	int32_t drawn = (int32_t)(smlm_gsm_drawn((uint32_t)at) & 0xffff) - 32768;

	if (block < SMLM_GSM_SOUNDS_VOICE)
		return ((int16_t)smlm_gsm_voice(at));
	switch (block) {
	case 6:				/* the loudest noise */
	case 7:
		return ((int16_t)drawn);
	case 8:				/* both ends of the scale, by turns */
		return (at % 74 < 37 ? INT16_MAX : INT16_MIN);
	case 9:				/* nothing */
		return (0);
	case 10:			/* one level */
		return (21000);
	case 11:			/* the highest tone there is, as loud as it can be */
		return (at % 2 == 0 ? INT16_MAX : INT16_MIN);
	case 12:			/* a few steps of noise */
		return ((int16_t)(drawn / 5000));
	case 13:			/* clicks in silence */
		return ((int16_t)(at % 97 == 0 ? drawn : 0));
	case 14:			/* a low sound with corners */
		return ((int16_t)smlm_gsm_swing(at, 80, 30000));
	case 15:			/* and one purer than a filter can follow */
		return ((int16_t)smlm_gsm_arcs(at - SMLM_GSM_SOUNDS_SAMPLES, 54,
		    20000));
	default:			/* a level that jumps up in one step and down in three */
		return ((int16_t)(at % 4 == 0 ? INT16_MAX : INT16_MIN + 1 +
		    (int32_t)(3 - at % 4) * 20000));
	}
}

/* A stranger's: first a block of ones alone, whose values are all the greatest and whose
 * lags are none, and then bytes drawn by chance. */
static inline uint8_t
smlm_gsm_strange_byte(size_t at)
{
	if (at < SMLM_GSM_SOUNDS_BYTES)
		return (UINT8_MAX);
	return ((uint8_t)(smlm_gsm_drawn((uint32_t)at + 1000000u) >> 7));
}

/* A number that says which samples count of them are: FNV-1a over their bytes, low first. */
static inline uint32_t
smlm_gsm_digest(const int16_t *samples, size_t count)
{
	uint32_t digest = 0x811C9DC5u;

	for (size_t i = 0; i < 2 * count; i++) {
		uint32_t sample = (uint16_t)samples[i / 2];

		digest = (digest ^ (sample >> i % 2 * 8 & 0xff)) * 0x01000193u;
	}
	return (digest);
}

#endif /* !SPEECH_GSM_SOUNDS_H */
