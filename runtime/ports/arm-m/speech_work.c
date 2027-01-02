/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How many instructions a block of recorded speech takes, to make and to play:
 * the walk for a QEMU machine whose clock counts one nanosecond an instruction,
 * in the firmware around the helpers' qualification (qualify_m_profile.c).  It
 * fails where a block of the vectors takes more than is stated here.  They are
 * instructions and no cycles: a chip's flash and its pipeline are not in them.
 */

#include <stdint.h>

#include "qualify_float_helpers.h"
#include "smlm_speech_vectors.h"
#include "speech.h"

enum {
	/* A twentieth above the 13,600 and the 7,970 that clang 23 gave. */
	MOST_TO_MAKE = 14300,
	MOST_TO_PLAY = 8400,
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
	smlm_qualify_write(" instructions a block\n");
}

/* The instructions since the clock stood at start, for one of TIMES blocks. */
static uint32_t
since(uint32_t start)
{
	return (((start - systick[2]) & 0xFFFFFFu) * INSTRUCTIONS_A_TICK /
	    TIMES);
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
	return (since(start));
}

static uint32_t
to_play(const smlm_speech_vector_t *v)
{
	smlm_speech_decoder_t decoder;
	int16_t samples[SMLM_SPEECH_BLOCK_SAMPLES];
	uint32_t start = systick[2];

	for (int i = 0; i < TIMES; i++)
		smlm_speech_decode(&decoder, v->block, v->size, samples);
	return (since(start));
}

bool
smlm_qualify_walk(void)
{
	uint32_t made = 0, played = 0;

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
	report("to make: ", made);
	report("to play: ", played);
	return (made > 0 && made <= MOST_TO_MAKE && played > 0 &&
	    played <= MOST_TO_PLAY);
}
