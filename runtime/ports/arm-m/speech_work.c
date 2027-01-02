/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How many instructions a block of recorded speech takes, to make and to play,
 * and a frame of the denser codec, half of its block; and the longest handler of a
 * microphone that records by either, and that of a recording's end, and the longest
 * hand over of a block to a loudspeaker: the walk for a QEMU machine whose clock counts
 * one nanosecond an instruction, in the firmware around the helpers' qualification
 * (qualify_m_profile.c).  It fails where one of the tests'
 * takes more than is stated here, and where the denser codec makes or plays anything
 * but what is expected.  They are instructions and no cycles: a chip's flash and its
 * pipeline are not in them.
 */

#include <stdint.h>

#include "qualify_float_helpers.h"
#include "samples.h"
#include "samples_input.h"
#include "smlm_speech_vectors.h"
#include "speech.h"
#include "speech_gsm.h"
#include "speech_gsm_whole.h"
#include "speech_gsm_made.h"

enum {
	/* A twentieth above the 13,600 and the 7,970 that clang 23 gave. */
	MOST_TO_MAKE = 14300,
	MOST_TO_PLAY = 8400,
	/* The same above 112,280, 33,000 and 28,240. */
	MOST_TO_MAKE_A_FRAME = 117900,
	MOST_FOR_A_PART = 34700,
	MOST_TO_PLAY_A_FRAME = 29700,
	/* The same above 33,240 and 72,240, of which cleaning a voice of hiss is 11,700. */
	MOST_TO_HEAR = 34900,
	MOST_TO_HEAR_DENSE = 75900,
	/* The same above 26,480 and 78,240, of which the sound's first two runs are some
	 * 15,000. */
	MOST_TO_TAKE = 27800,
	MOST_TO_TAKE_DENSE = 82200,
	/* The same above 35,640 and 244,640. */
	MOST_TO_END = 37400,
	MOST_TO_END_DENSE = 256900,
	/* Two seconds and three runs: the last of them ends one frame and begins another. */
	RECORDED_MS = 2024,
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

/* What a frame of the denser codec took at the most to make, over the tests' sounds. */
typedef struct {
	uint32_t	frame;	/* 0 where a block is another than it should be */
	uint32_t	part;	/* the longest one */
} frame_work_t;

static uint32_t
greater(uint32_t a, uint32_t b)
{
	return (a > b ? a : b);
}

static frame_work_t
to_make_a_frame(void)
{
	smlm_speech_gsm_encoder_t encoder;
	uint8_t block[SMLM_SPEECH_GSM_BLOCK_BYTES];
	frame_work_t most = { 0 };

	smlm_speech_gsm_encoder_begin(&encoder);
	for (size_t frame = 0; frame < 2 * SMLM_GSM_SOUNDS_BLOCKS; frame++) {
		int16_t said[SMLM_SPEECH_GSM_FRAME_SAMPLES];
		size_t at = frame * SMLM_SPEECH_GSM_FRAME_SAMPLES, size = 0;
		uint32_t took = 0;

		for (size_t i = 0; i < SMLM_SPEECH_GSM_FRAME_SAMPLES; i++)
			said[i] = smlm_gsm_sound(at + i);
		for (unsigned part = 0; part < SMLM_SPEECH_GSM_PARTS; part++) {
			uint32_t start = systick[2], part_took;

			size = smlm_speech_gsm_encode(&encoder, part, said,
			    SMLM_SPEECH_GSM_FRAME_SAMPLES, block,
			    frame % 2 == 0 ? 0 : SMLM_SPEECH_GSM_FRAME_BYTES);
			part_took = since(start, 1);
			most.part = greater(most.part, part_took);
			took += part_took;
		}
		most.frame = greater(most.frame, took);
		if (frame % 2 != 0 && (size != sizeof(block) ||
		    __builtin_memcmp(block, smlm_gsm_made[frame / 2], size) != 0))
			return ((frame_work_t){ 0 });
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

		smlm_gsm_play(&decoder, smlm_gsm_made[b],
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

static void
source_open(smlm_samples_input_t *input)
{
	(void)input;
}

static uint32_t
source_lock(void)
{
	return (0);
}

static void
source_unlock(uint32_t before)
{
	(void)before;
}

void
smlm_device_ready(smlm_ready_t *ready)
{
	(void)ready;
}

/*
 * What the longest report of a run takes while a recording by the codec is made and taken, and
 * what the last one does, which has the end to do too.
 */
static uint32_t
to_hear(int64_t codec, uint32_t *last)
{
	static const smlm_samples_source_t source = { .greatest_factor = 384,
	    .most_hiss = 16, .open = source_open, .start = source_open, .stop = source_open,
	    .lock = source_lock, .unlock = source_unlock };
	smlm_samples_input_t input = { 0 };
	smlm_ready_t ready;
	uint32_t most = 0;

	smlm_samples_input_configure((void *)(uintptr_t)&source, &ready, &input, &codec, NULL, 0);
	smlm_samples_input_calls[SMLM_KINDS_OPERATION_Samples_input_record](&input, RECORDED_MS, 0, 0);
	for (uint32_t run = 0; input.left > 0; run++) {
		const smlm_scope_t *const take =
		    &smlm_samples_input_scopes[SMLM_KINDS_OPERATION_Samples_input_take];
		smlm_lent_t lent;
		uint32_t start;

		for (uint32_t i = 0; i < SMLM_SAMPLES_HEARD_RUN; i++)
			input.runs[0][i] = (int16_t)(smlm_gsm_sound((run *
			    SMLM_SAMPLES_HEARD_RUN + i) / 2) / 256);
		start = systick[2];
		smlm_samples_heard(&input, input.runs[0]);
		*last = since(start, 1);
		if (input.left > 0)
			most = greater(most, *last);
		if (take->open(&input, 0, 0, 0, &lent) == 0)
			take->close(&input, lent.length);
	}
	return (most);
}

static void
port_open(smlm_samples_output_t *output)
{
	(void)output;
}

static bool
port_stopped(smlm_samples_output_t *output)
{
	return (output->playing == 0);
}

static void
port_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	(void)output;
	(void)run;
}

/* What the close of a block takes at the most, one of each length that the codecs have. */
static uint32_t
to_take(const uint8_t *block, uint32_t size)
{
	static const smlm_samples_port_t port = { .open = port_open,
	    .stopped = port_stopped, .start = port_start, .stop = port_open,
	    .lock = source_lock, .unlock = source_unlock };
	const smlm_scope_t *const send =
	    &smlm_samples_scopes[SMLM_KINDS_OPERATION_Samples_output_sendRecorded];
	smlm_samples_output_t output = { 0 };
	smlm_ready_t ready;
	smlm_lent_t lent;
	uint32_t start;

	smlm_samples_configure((void *)(uintptr_t)&port, &ready, &output, NULL, NULL, 0);
	(void)send->open(&output, 0, 0, 0, &lent);
	__builtin_memcpy(lent.room, block, size);
	start = systick[2];
	send->close(&output, size);
	return (since(start, 1));
}

bool
smlm_qualify_walk(void)
{
	uint32_t hear, hear_dense, end, end_dense, take = 0, take_dense = 0;
	uint32_t made = 0, played = 0, played_a_frame;
	frame_work_t made_a_frame;

	systick[1] = 0xFFFFFFu;
	systick[2] = 0;
	systick[0] = SYSTICK_RUNS;
	for (size_t i = 0; i < VECTORS; i++) {
		const smlm_speech_vector_t *v = &smlm_speech_vectors[i];
		uint32_t make = v->count == 0 ? 0 : to_make(v);
		uint32_t play = to_play(v);

		made = make > made ? make : made;
		played = play > played ? play : played;
		take = greater(take, to_take(v->block, v->size));
	}
	hear = to_hear(SMLM_KINDS_WORD_Samples_input_codec_adpcm, &end);
	hear_dense = to_hear(SMLM_KINDS_WORD_Samples_input_codec_gsm, &end_dense);
	for (size_t b = 0; b < SMLM_GSM_SOUNDS_BLOCKS; b++)
		take_dense = greater(take_dense,
		    to_take(smlm_gsm_made[b], sizeof(smlm_gsm_made[b])));
	made_a_frame = to_make_a_frame();
	played_a_frame = to_play_a_frame();
	report("a block, to make: ", made);
	report("a block, to play: ", played);
	report("a frame of the denser codec, to make: ", made_a_frame.frame);
	report("its longest part: ", made_a_frame.part);
	report("a frame of the denser codec, to play: ", played_a_frame);
	report("the longest report of a microphone that records: ", hear);
	report("the same by the denser codec: ", hear_dense);
	report("the report that ends a recording: ", end);
	report("the same by the denser codec: ", end_dense);
	report("a block handed to a loudspeaker: ", take);
	report("the same of the denser codec: ", take_dense);
	return (made > 0 && made <= MOST_TO_MAKE && played > 0 &&
	    played <= MOST_TO_PLAY && made_a_frame.frame > 0 &&
	    made_a_frame.frame <= MOST_TO_MAKE_A_FRAME &&
	    made_a_frame.part <= MOST_FOR_A_PART && played_a_frame > 0 &&
	    played_a_frame <= MOST_TO_PLAY_A_FRAME && hear > 0 &&
	    hear <= MOST_TO_HEAR && hear_dense > 0 &&
	    hear_dense <= MOST_TO_HEAR_DENSE &&
	    end <= MOST_TO_END && end_dense <= MOST_TO_END_DENSE && take <= MOST_TO_TAKE &&
	    take_dense <= MOST_TO_TAKE_DENSE);
}
