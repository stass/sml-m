/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "speech.h"

/* A code's parts: the sign, and whether it has the step, its half, a quarter. */
enum { MINUS = 8, WHOLE = 4, HALF = 2, QUARTER = 1, LOW = 7 };

static const int16_t step_size[] = { SMLM_SPEECH_STEP_SIZE_ROW };
static const int8_t move[] = { SMLM_SPEECH_MOVE_ROW };

static_assert(sizeof(step_size) / sizeof(step_size[0]) ==
    SMLM_SPEECH_LAST_STEP + 1);
static_assert(sizeof(move) == LOW + 1);
static_assert(SMLM_SPEECH_CODE_BITS == 4 && SMLM_SPEECH_HEAD_BYTES == 4);

static int32_t
held(int32_t value, int32_t least, int32_t most)
{
	if (value < least)
		return (least);
	if (value > most)
		return (most);
	return (value);
}

/* Goes on by the sample that code stands for. */
static void
follow(smlm_speech_place_t *place, unsigned code)
{
	int32_t size = step_size[place->step];
	int32_t reach = size >> 3;

	reach += (code & WHOLE) != 0 ? size : 0;
	reach += (code & HALF) != 0 ? size >> 1 : 0;
	reach += (code & QUARTER) != 0 ? size >> 2 : 0;
	place->sample = (int16_t)held(place->sample +
	    ((code & MINUS) != 0 ? -reach : reach), INT16_MIN, INT16_MAX);
	place->step = (uint8_t)held(place->step + move[code & LOW], 0,
	    SMLM_SPEECH_LAST_STEP);
}

/* The code for the way from place to sample, which place then goes. */
static unsigned
approach(smlm_speech_place_t *place, int16_t sample)
{
	int32_t size = step_size[place->step];
	int32_t left = sample - place->sample;
	unsigned code = left < 0 ? MINUS : 0;

	left = left < 0 ? -left : left;
	for (unsigned part = WHOLE; part != 0; part >>= 1, size >>= 1)
		if (left >= size) {
			code |= part;
			left -= size;
		}
	follow(place, code);
	return (code);
}

/* The sample at the place, or behind the last one that one again. */
static int16_t
sample_at(const int16_t *samples, size_t count, size_t at)
{
	return (samples[at < count ? at : count - 1]);
}

void
smlm_speech_encoder_begin(smlm_speech_encoder_t *encoder)
{
	*encoder = (smlm_speech_encoder_t){ 0 };
}

size_t
smlm_speech_encode(smlm_speech_encoder_t *encoder, const int16_t *samples,
    size_t count, uint8_t block[static SMLM_SPEECH_BLOCK_BYTES])
{
	smlm_speech_place_t *place = &encoder->place;
	size_t at = SMLM_SPEECH_HEAD_BYTES;
	uint16_t first;

	if (count == 0 || count > SMLM_SPEECH_BLOCK_SAMPLES)
		return (0);
	place->sample = samples[0];
	first = (uint16_t)samples[0];
	block[0] = (uint8_t)first;
	block[1] = (uint8_t)(first >> 8);
	block[SMLM_SPEECH_HEAD_STEP] = place->step;
	block[3] = 0;
	for (size_t next = 1; next < count || at % SMLM_SPEECH_GROUP_BYTES != 0;
	    next += 2) {
		unsigned early = approach(place, sample_at(samples, count, next));
		unsigned late = approach(place,
		    sample_at(samples, count, next + 1));

		block[at++] = (uint8_t)(early | late << 4);
	}
	return (at);
}

size_t
smlm_speech_samples(const uint8_t *block, size_t size)
{
	(void)block;
	if (size < SMLM_SPEECH_HEAD_BYTES || size > SMLM_SPEECH_BLOCK_BYTES ||
	    size % SMLM_SPEECH_GROUP_BYTES != 0)
		return (0);
	return (1 + (size - SMLM_SPEECH_HEAD_BYTES) * 2);
}

void
smlm_speech_decoder_begin(smlm_speech_decoder_t *decoder)
{
	*decoder = (smlm_speech_decoder_t){ 0 };
}

size_t
smlm_speech_decode(smlm_speech_decoder_t *decoder, const uint8_t *block,
    size_t size, int16_t samples[static SMLM_SPEECH_BLOCK_SAMPLES])
{
	smlm_speech_place_t *place = &decoder->place;
	size_t count = smlm_speech_samples(block, size);
	size_t to = 0;

	if (count == 0)
		return (0);
	place->sample = (int16_t)(uint16_t)(block[0] | block[1] << 8);
	place->step = (uint8_t)held(block[SMLM_SPEECH_HEAD_STEP], 0,
	    SMLM_SPEECH_LAST_STEP);
	samples[to++] = place->sample;
	for (size_t at = SMLM_SPEECH_HEAD_BYTES; at < size; at++) {
		follow(place, block[at] & 0xfu);
		samples[to++] = place->sample;
		follow(place, block[at] >> 4);
		samples[to++] = place->sample;
	}
	return (count);
}
