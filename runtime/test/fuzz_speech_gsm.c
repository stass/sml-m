/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "fuzz_speech_gsm.h"

#include <stdlib.h>
#include <string.h>

#include "speech_gsm.h"
#include "speech_gsm_whole.h"

enum {
	FRAME = SMLM_SPEECH_GSM_FRAME_SAMPLES,
	SAMPLES = SMLM_SPEECH_GSM_BLOCK_SAMPLES,
	HALF = SMLM_SPEECH_GSM_FRAME_BYTES,
	BYTES = SMLM_SPEECH_GSM_BLOCK_BYTES,
	MARK = 0x5A5A
};

static void
play(smlm_speech_gsm_decoder_t *decoder, const uint8_t *data, size_t size)
{
	int16_t samples[SAMPLES + 1];
	size_t count;
	/* A copy of its own size, behind which a sanitizer sees a read. */
	uint8_t *block = malloc(size > 0 ? size : 1);

	if (block == NULL)
		abort();
	if (size > 0)
		memcpy(block, data, size);
	for (size_t i = 0; i <= SAMPLES; i++)
		samples[i] = MARK;
	count = smlm_gsm_play(decoder, block, size, samples);
	if (count != smlm_speech_gsm_samples(size) ||
	    count != (size == BYTES ? SAMPLES : size == HALF ? FRAME : 0))
		abort();
	for (size_t i = count; i <= SAMPLES; i++)
		if (samples[i] != MARK)
			abort();
	free(block);
}

static void
play_a_strangers(const uint8_t *data, size_t size)
{
	smlm_speech_gsm_decoder_t decoder;

	smlm_speech_gsm_decoder_begin(&decoder);
	for (; size >= BYTES; data += BYTES, size -= BYTES)
		play(&decoder, data, BYTES);
	play(&decoder, data, size);
}

static void
make_and_play(const uint8_t *data, size_t size)
{
	smlm_speech_gsm_encoder_t encoder;
	smlm_speech_gsm_decoder_t before, decoder;

	smlm_speech_gsm_encoder_begin(&encoder);
	smlm_speech_gsm_decoder_begin(&before);
	for (bool is_second = false; size >= sizeof(int16_t); is_second = !is_second) {
		static uint8_t block[BYTES];
		int16_t samples[FRAME], played[SAMPLES];
		size_t count = size / sizeof(samples[0]);

		count = count < FRAME ? count : FRAME;
		memcpy(samples, data, count * sizeof(samples[0]));
		data += count * sizeof(samples[0]);
		size -= count * sizeof(samples[0]);
		if (smlm_gsm_code(&encoder, samples, count, block,
		    is_second ? HALF : 0) != (size_t)(is_second ? BYTES : HALF))
			abort();
		/* The block so far, from where it began. */
		decoder = before;
		smlm_gsm_play(&decoder, block, is_second ? BYTES : HALF,
		    played);
		if (memcmp(decoder.past.residual, encoder.past.residual,
		    sizeof(decoder.past.residual) - 40 * sizeof(int16_t)) != 0 ||
		    memcmp(decoder.past.ratios, encoder.past.ratios,
		    sizeof(decoder.past.ratios)) != 0)
			abort();
		if (is_second)
			before = decoder;
	}
}

void
smlm_fuzz_speech_gsm(const uint8_t *data, size_t size)
{
	play_a_strangers(data, size);
	make_and_play(data, size);
}

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_fuzz_speech_gsm(data, size);
	return (0);
}
