/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How many instructions a block of recorded speech takes, to make and to play,
 * and a frame of the denser codec, half of its block: the walk for a QEMU machine
 * whose clock counts one nanosecond an instruction, in the firmware around the
 * helpers' qualification (qualify_m_profile.c).  It fails where one of the tests'
 * takes more than is stated here, and where the denser codec makes or plays anything
 * but what is expected.  They are instructions and no cycles: a chip's flash and its
 * pipeline are not in them.
 */

#include <stdint.h>

#include "qualify_float_helpers.h"
#include "smlm_speech_vectors.h"
#include "speech.h"
#include "speech_gsm.h"
#include "speech_gsm_made.h"

enum {
	/* A twentieth above the 13,600 and the 7,970 that clang 23 gave. */
	MOST_TO_MAKE = 14300,
	MOST_TO_PLAY = 8400,
	/* The same above 135,440 and 39,960. */
	MOST_TO_MAKE_A_FRAME = 142200,
	MOST_TO_PLAY_A_FRAME = 41950,
	TIMES = 16,
	VECTORS = sizeof(smlm_speech_vectors) / sizeof(smlm_speech_vectors[0]),
	INSTRUCTIONS_A_TICK = 40,	/* at the machine's 25 MHz */
	SYSTICK_RUNS = 5		/* enabled, from the core's clock */
};

static volatile uint32_t *const systick = (volatile uint32_t *)0xE000E010u;

static void
report(const char *what, uint32_t number)
{
	char digits[11];
	char *at = &digits[sizeof(digits) - 1];

	*at = '\0';
	do {
		*--at = (char)('0' + number % 10);
	} while ((number /= 10) != 0);
	smlm_qualify_write(what);
	smlm_qualify_write(at);
	smlm_qualify_write(" instructions\n");
}

/* The instructions since the clock stood at start, for one of so many times. */
static uint32_t
since(uint32_t start, uint32_t times)
{
	return (((start - systick[2]) & 0xFFFFFFu) * INSTRUCTIONS_A_TICK /
	    times);
}

static uint32_t
to_make(const smlm_speech_vector_t *v)
{
	smlm_speech_encoder_t encoder;
	uint8_t block[SMLM_SPEECH_BLOCK_BYTES];
	uint32_t start = systick[2];

	for (int i = 0; i < TIMES; i++) {
		encoder.place.step = v->block[SMLM_SPEECH_HEAD_STEP];
		smlm_speech_encode(&encoder, v->samples, v->count, block);
	}
	return (since(start, TIMES));
}

static uint32_t
to_play(const smlm_speech_vector_t *v)
{
	smlm_speech_decoder_t decoder;
	int16_t samples[SMLM_SPEECH_BLOCK_SAMPLES];
	uint32_t start = systick[2];

	for (int i = 0; i < TIMES; i++)
		smlm_speech_decode(&decoder, v->block, v->size, samples);
	return (since(start, TIMES));
}

/* The most that a frame of the denser codec takes to make, over the tests' sounds, or 0
 * where a block is another than it should be. */
static uint32_t
to_make_a_frame(void)
{
	smlm_speech_gsm_encoder_t encoder;
	uint8_t block[SMLM_SPEECH_GSM_BLOCK_BYTES];
	uint32_t most = 0;

	smlm_speech_gsm_encoder_begin(&encoder);
	for (size_t frame = 0; frame < 2 * SMLM_GSM_SOUNDS_BLOCKS; frame++) {
		int16_t said[SMLM_SPEECH_GSM_FRAME_SAMPLES];
		size_t at = frame * SMLM_SPEECH_GSM_FRAME_SAMPLES, size;
		uint32_t start, took;

		for (size_t i = 0; i < SMLM_SPEECH_GSM_FRAME_SAMPLES; i++)
			said[i] = smlm_gsm_sound(at + i);
		start = systick[2];
		size = smlm_speech_gsm_encode(&encoder, said,
		    SMLM_SPEECH_GSM_FRAME_SAMPLES, block,
		    frame % 2 == 0 ? 0 : SMLM_SPEECH_GSM_FRAME_BYTES);
		took = since(start, 1);
		most = took > most ? took : most;
		if (frame % 2 != 0 && (size != sizeof(block) ||
		    __builtin_memcmp(block, smlm_gsm_made[frame / 2], size) != 0))
			return (0);
	}
	return (most);
}

/* The same to play one. */
static uint32_t
to_play_a_frame(void)
{
	smlm_speech_gsm_decoder_t decoder;
	uint32_t most = 0;

	smlm_speech_gsm_decoder_begin(&decoder);
	for (size_t b = 0; b < SMLM_GSM_SOUNDS_BLOCKS; b++) {
		int16_t samples[SMLM_SPEECH_GSM_BLOCK_SAMPLES];
		uint32_t start = systick[2], took;

		smlm_speech_gsm_decode(&decoder, smlm_gsm_made[b],
		    SMLM_SPEECH_GSM_BLOCK_BYTES, samples);
		took = since(start, 2);
		most = took > most ? took : most;
		for (size_t half = 0; half < 2; half++)
			if (smlm_gsm_digest(
			    &samples[half * SMLM_SPEECH_GSM_FRAME_SAMPLES],
			    SMLM_SPEECH_GSM_FRAME_SAMPLES) !=
			    smlm_gsm_played[2 * b + half])
				return (0);
	}
	return (most);
}

bool
smlm_qualify_walk(void)
{
	uint32_t made = 0, played = 0, made_a_frame, played_a_frame;

	systick[1] = 0xFFFFFFu;
	systick[2] = 0;
	systick[0] = SYSTICK_RUNS;
	for (size_t i = 0; i < VECTORS; i++) {
		const smlm_speech_vector_t *v = &smlm_speech_vectors[i];
		uint32_t make = v->count == 0 ? 0 : to_make(v);
		uint32_t play = to_play(v);

		made = make > made ? make : made;
		played = play > played ? play : played;
	}
	made_a_frame = to_make_a_frame();
	played_a_frame = to_play_a_frame();
	report("a block, to make: ", made);
	report("a block, to play: ", played);
	report("a frame of the denser codec, to make: ", made_a_frame);
	report("a frame of the denser codec, to play: ", played_a_frame);
	return (made > 0 && made <= MOST_TO_MAKE && played > 0 &&
	    played <= MOST_TO_PLAY && made_a_frame > 0 &&
	    made_a_frame <= MOST_TO_MAKE_A_FRAME && played_a_frame > 0 &&
	    played_a_frame <= MOST_TO_PLAY_A_FRAME);
}
