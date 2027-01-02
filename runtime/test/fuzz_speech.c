/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "fuzz_speech.h"

#include <stdlib.h>
#include <string.h>

#include "speech.h"

enum { SAMPLES = SMLM_SPEECH_BLOCK_SAMPLES, MARK = 0x5A5A };

/* Plays block into samples, whose rest it marks, from a decoder that was at
 * sample and step. */
static size_t
play(const uint8_t *block, size_t size, int16_t sample, uint8_t step,
    int16_t samples[static SAMPLES + 1])
{
	smlm_speech_decoder_t decoder = { { sample, step } };
	size_t count;

	for (size_t i = 0; i <= SAMPLES; i++)
		samples[i] = MARK;
	count = smlm_speech_decode(&decoder, block, size, samples);
	if (count != smlm_speech_samples(block, size) || count > SAMPLES)
		abort();
	for (size_t i = count; i <= SAMPLES; i++)
		if (samples[i] != MARK)
			abort();
	if (count > 0 && samples[count - 1] != decoder.place.sample)
		abort();
	return (count);
}

static void
play_a_strangers(const uint8_t *data, size_t size)
{
	int16_t samples[SAMPLES + 1], again[SAMPLES + 1];
	/* A copy of its own size, behind which a sanitizer sees a read. */
	uint8_t *block = malloc(size > 0 ? size : 1);

	if (block == NULL)
		return;
	if (size > 0)
		memcpy(block, data, size);
	if (play(block, size, 0, 0, samples) !=
	    play(block, size, INT16_MIN, SMLM_SPEECH_LAST_STEP, again) ||
	    memcmp(samples, again, sizeof(samples)) != 0)
		abort();
	free(block);
}

static void
make_and_play(const uint8_t *data, size_t size)
{
	smlm_speech_encoder_t encoder;
	int16_t samples[SAMPLES], played[SAMPLES + 1];
	uint8_t block[SMLM_SPEECH_BLOCK_BYTES];
	size_t count = size / sizeof(samples[0]);
	size_t bytes, heard;

	smlm_speech_encoder_begin(&encoder);
	if (count == 0)
		return;
	count = count < SAMPLES ? count : SAMPLES;
	memcpy(samples, data, count * sizeof(samples[0]));
	/* The second block begins at a step that the first one left. */
	for (int i = 0; i < 2; i++) {
		bytes = smlm_speech_encode(&encoder, samples, count, block);
		heard = play(block, bytes, 0, 0, played);
		if (heard < count ||
		    heard >= count + SMLM_SPEECH_GROUP_SAMPLES ||
		    played[0] != samples[0] ||
		    played[heard - 1] != encoder.place.sample)
			abort();
	}
}

void
smlm_fuzz_speech(const uint8_t *data, size_t size)
{
	play_a_strangers(data, size);
	make_and_play(data, size);
}

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_fuzz_speech(data, size);
	return (0);
}
