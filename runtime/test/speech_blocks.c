/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The codec of recorded speech: blocks as the encoders and the decoders of
 * others make and play them, a recording of several blocks each played alone,
 * every length of a last block, bytes that are no block, and the promises of
 * the fuzz target over its findings.
 */

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fuzz_speech.h"
#include "smlm_speech_vectors.h"
#include "speech.h"
#include "unit.h"

enum {
	SAMPLES = SMLM_SPEECH_BLOCK_SAMPLES,
	BYTES = SMLM_SPEECH_BLOCK_BYTES,
	BLOCKS = 5,
	VECTORS = sizeof(smlm_speech_vectors) / sizeof(smlm_speech_vectors[0])
};

/* A row of samples that rises and falls with a voice's pace, never the same
 * twice: three triangles of other lengths. */
static int16_t
voice(size_t at)
{
	int32_t sum = 0;

	for (size_t part = 0; part < 3; part++) {
		size_t length = 57u - 20u * part;
		size_t in = at % length;

		sum += (int32_t)(in < length / 2 ? in : length - in) *
		    (int32_t)(300u >> part);
	}
	return ((int16_t)(sum - 6000));
}

/* SMLM_CHECK_EQ for counts and sizes. */
#define	CHECK_SIZE(unit, got, want)					\
	SMLM_CHECK_EQ(unit, (intmax_t)(got), (intmax_t)(want))

static void
test_made_as_others(smlm_unit_t *unit)
{
	for (size_t i = 0; i < VECTORS; i++) {
		const smlm_speech_vector_t *v = &smlm_speech_vectors[i];
		smlm_speech_encoder_t encoder;
		uint8_t block[BYTES];

		if (v->count == 0)
			continue;
		smlm_speech_encoder_begin(&encoder);
		encoder.place.step = v->block[SMLM_SPEECH_HEAD_STEP];
		CHECK_SIZE(unit, smlm_speech_encode(&encoder, v->samples,
		    v->count, block), v->size);
		SMLM_CHECK(unit, memcmp(block, v->block, v->size) == 0);
	}
}

static void
test_played_as_others(smlm_unit_t *unit)
{
	for (size_t i = 0; i < VECTORS; i++) {
		const smlm_speech_vector_t *v = &smlm_speech_vectors[i];
		smlm_speech_decoder_t decoder;
		int16_t samples[SAMPLES];

		smlm_speech_decoder_begin(&decoder);
		CHECK_SIZE(unit, smlm_speech_decode(&decoder, v->block,
		    v->size, samples), v->heard_count);
		SMLM_CHECK(unit, memcmp(samples, v->heard,
		    v->heard_count * sizeof(samples[0])) == 0);
	}
}

/* Each block of a recording is played alone as it is in the row, near to what
 * was said, and begins at the step where the one before it ended. */
static void
test_each_block_alone(smlm_unit_t *unit)
{
	smlm_speech_encoder_t encoder;
	smlm_speech_decoder_t in_the_row;
	int64_t power = 0, error = 0;

	smlm_speech_encoder_begin(&encoder);
	smlm_speech_decoder_begin(&in_the_row);
	for (size_t b = 0; b < BLOCKS; b++) {
		smlm_speech_decoder_t alone;
		int16_t said[SAMPLES], heard[SAMPLES], again[SAMPLES];
		uint8_t block[BYTES], step = encoder.place.step;

		for (size_t i = 0; i < SAMPLES; i++)
			said[i] = voice(b * SAMPLES + i);
		CHECK_SIZE(unit, smlm_speech_encode(&encoder, said, SAMPLES,
		    block), BYTES);
		SMLM_CHECK_EQ(unit, block[SMLM_SPEECH_HEAD_STEP], step);
		SMLM_CHECK(unit, b == 0 || step > 0);
		smlm_speech_decoder_begin(&alone);
		smlm_speech_decode(&alone, block, BYTES, heard);
		smlm_speech_decode(&in_the_row, block, BYTES, again);
		SMLM_CHECK(unit, memcmp(heard, again, sizeof(heard)) == 0);
		for (size_t i = 0; i < SAMPLES; i++) {
			int64_t off = heard[i] - said[i];

			power += (int64_t)said[i] * said[i];
			error += off * off;
		}
	}
	SMLM_CHECK(unit, error * 100 < power);
}

/* A last block of every length: whole groups, no byte and no sample behind
 * them, and the last sample again to the group's end. */
static void
test_lengths(smlm_unit_t *unit)
{
	for (size_t count = 1; count <= SAMPLES; count++) {
		smlm_speech_encoder_t encoder;
		smlm_speech_decoder_t decoder;
		int16_t said[SAMPLES], padded[SAMPLES], heard[SAMPLES + 1];
		uint8_t block[BYTES], whole[BYTES];
		size_t groups = (count - 1 + SMLM_SPEECH_GROUP_SAMPLES - 1) /
		    SMLM_SPEECH_GROUP_SAMPLES;
		size_t size = SMLM_SPEECH_HEAD_BYTES +
		    groups * SMLM_SPEECH_GROUP_BYTES;
		size_t samples = 1 + groups * SMLM_SPEECH_GROUP_SAMPLES;

		for (size_t i = 0; i < SAMPLES; i++) {
			said[i] = voice(i);
			padded[i] = voice(i < count ? i : count - 1);
		}
		memset(block, 0xA5, sizeof(block));
		smlm_speech_encoder_begin(&encoder);
		CHECK_SIZE(unit, smlm_speech_encode(&encoder, said, count,
		    block), size);
		for (size_t at = size; at < BYTES; at++)
			SMLM_CHECK_EQ(unit, block[at], 0xA5);
		smlm_speech_encoder_begin(&encoder);
		smlm_speech_encode(&encoder, padded, SAMPLES, whole);
		SMLM_CHECK(unit, memcmp(block, whole, size) == 0);

		CHECK_SIZE(unit, smlm_speech_samples(block, size), samples);
		heard[samples] = 12345;
		smlm_speech_decoder_begin(&decoder);
		CHECK_SIZE(unit, smlm_speech_decode(&decoder, block, size,
		    heard), samples);
		SMLM_CHECK_EQ(unit, heard[samples], 12345);
	}
}

/* A count that no block has writes nothing.  The room is for more than a block,
 * so that one which is taken all the same is seen and breaks nothing. */
static void
test_no_count(smlm_unit_t *unit)
{
	static const int16_t said[2 * SAMPLES];
	uint8_t room[2 * BYTES] = { 7 };
	smlm_speech_encoder_t encoder;

	smlm_speech_encoder_begin(&encoder);
	CHECK_SIZE(unit, smlm_speech_encode(&encoder, said, 0, room), 0);
	CHECK_SIZE(unit, smlm_speech_encode(&encoder, said, SAMPLES + 1, room),
	    0);
	SMLM_CHECK_EQ(unit, room[0], 7);
}

static void
test_no_block(smlm_unit_t *unit)
{
	static const uint8_t bytes[2 * BYTES];
	smlm_speech_decoder_t decoder;
	int16_t samples[SAMPLES] = { 7 };

	smlm_speech_decoder_begin(&decoder);
	for (size_t size = 0; size <= sizeof(bytes); size++) {
		if (size >= SMLM_SPEECH_HEAD_BYTES && size <= BYTES &&
		    size % SMLM_SPEECH_GROUP_BYTES == 0)
			continue;
		CHECK_SIZE(unit, smlm_speech_samples(bytes, size), 0);
		CHECK_SIZE(unit, smlm_speech_decode(&decoder, bytes, size,
		    samples), 0);
	}
	SMLM_CHECK_EQ(unit, samples[0], 7);
}

/* A step beyond the table is its last one. */
static void
test_step_beyond(smlm_unit_t *unit)
{
	int16_t last[SAMPLES], beyond[SAMPLES];
	smlm_speech_decoder_t decoder;
	uint8_t block[BYTES];

	memcpy(block, smlm_speech_vectors[0].block, BYTES);
	block[SMLM_SPEECH_HEAD_STEP] = SMLM_SPEECH_LAST_STEP;
	smlm_speech_decoder_begin(&decoder);
	smlm_speech_decode(&decoder, block, BYTES, last);
	for (unsigned step = SMLM_SPEECH_LAST_STEP + 1; step <= UINT8_MAX;
	    step++) {
		block[SMLM_SPEECH_HEAD_STEP] = (uint8_t)step;
		smlm_speech_decode(&decoder, block, BYTES, beyond);
		SMLM_CHECK(unit, memcmp(last, beyond, sizeof(last)) == 0);
	}
}

/* Every committed finding of the fuzz target replays without an abort. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1u << 12];
	char path[1024];
	struct dirent *entry;
	FILE *file;
	DIR *dir = opendir(SMLM_FUZZ_SPEECH_FINDINGS);
	size_t size;
	int n;

	SMLM_CHECK(unit, dir != NULL);
	if (dir == NULL)
		return;
	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_SPEECH_FINDINGS, entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "rb")) == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__,
			    entry->d_name);
			continue;
		}
		size = fread(input, 1, sizeof(input), file);
		fclose(file);
		/* One that fills the room may have been cut. */
		SMLM_CHECK(unit, size < sizeof(input));
		smlm_fuzz_speech(input, size);
	}
	closedir(dir);
}

/* The vectors, each byte of a head changed, keep the fuzz target's promises. */
static void
test_vectors_fuzz(smlm_unit_t *unit)
{
	(void)unit;
	for (size_t i = 0; i < VECTORS; i++)
		for (size_t at = 0; at < SMLM_SPEECH_HEAD_BYTES; at++) {
			uint8_t block[BYTES];

			memcpy(block, smlm_speech_vectors[i].block, BYTES);
			block[at] ^= 0xff;
			smlm_fuzz_speech(block, BYTES);
		}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_made_as_others),
	SMLM_UNIT_CASE(test_played_as_others),
	SMLM_UNIT_CASE(test_each_block_alone),
	SMLM_UNIT_CASE(test_lengths),
	SMLM_UNIT_CASE(test_no_count),
	SMLM_UNIT_CASE(test_no_block),
	SMLM_UNIT_CASE(test_step_beyond),
	SMLM_UNIT_CASE(test_findings_replay),
	SMLM_UNIT_CASE(test_vectors_fuzz),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
