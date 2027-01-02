/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The denser codec of recorded speech: blocks as libgsm makes and plays them, those of a
 * stranger too; a recording that ends within a block; a voice behind a block that is
 * missing; what is no block; and the promises of the fuzz target over its findings.
 */

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fuzz_speech_gsm.h"
#include "speech_gsm.h"
#include "speech_gsm_made.h"
#include "unit.h"

enum {
	FRAME = SMLM_SPEECH_GSM_FRAME_SAMPLES,
	SAMPLES = SMLM_SPEECH_GSM_BLOCK_SAMPLES,
	HALF = SMLM_SPEECH_GSM_FRAME_BYTES,
	BYTES = SMLM_SPEECH_GSM_BLOCK_BYTES,
	BLOCKS = SMLM_GSM_SOUNDS_BLOCKS
};

static_assert((int)SMLM_GSM_SOUNDS_SAMPLES == (int)SAMPLES &&
    (int)SMLM_GSM_SOUNDS_BYTES == (int)BYTES);

/* SMLM_CHECK_EQ for counts and sizes. */
#define	CHECK_SIZE(unit, got, want)					\
	SMLM_CHECK_EQ(unit, (intmax_t)(got), (intmax_t)(want))

/* Writes count samples of the sounds, from the one at from on. */
static void
say(int16_t *samples, size_t from, size_t count)
{
	for (size_t i = 0; i < count; i++)
		samples[i] = smlm_gsm_sound(from + i);
}

static void
test_made_as_others(smlm_unit_t *unit)
{
	smlm_speech_gsm_encoder_t encoder;

	smlm_speech_gsm_encoder_begin(&encoder);
	for (size_t b = 0; b < BLOCKS; b++) {
		int16_t said[FRAME];
		uint8_t block[BYTES];

		say(said, b * SAMPLES, FRAME);
		CHECK_SIZE(unit, smlm_speech_gsm_encode(&encoder, said, FRAME,
		    block, 0), HALF);
		say(said, b * SAMPLES + FRAME, FRAME);
		CHECK_SIZE(unit, smlm_speech_gsm_encode(&encoder, said, FRAME,
		    block, HALF), BYTES);
		SMLM_CHECK(unit, memcmp(block, smlm_gsm_made[b], BYTES) == 0);
	}
}

/* Plays block and holds each of its frames to the digests. */
static void
check_played(smlm_unit_t *unit, smlm_speech_gsm_decoder_t *decoder,
    const uint8_t block[BYTES], const uint32_t digests[2])
{
	int16_t samples[SAMPLES];

	CHECK_SIZE(unit, smlm_speech_gsm_decode(decoder, block, BYTES, samples),
	    SAMPLES);
	SMLM_CHECK_EQ(unit, smlm_gsm_digest(samples, FRAME), digests[0]);
	SMLM_CHECK_EQ(unit, smlm_gsm_digest(&samples[FRAME], FRAME), digests[1]);
}

static void
test_played_as_others(smlm_unit_t *unit)
{
	smlm_speech_gsm_decoder_t decoder;

	smlm_speech_gsm_decoder_begin(&decoder);
	for (size_t b = 0; b < BLOCKS; b++)
		check_played(unit, &decoder, smlm_gsm_made[b],
		    &smlm_gsm_played[2 * b]);
}

/* Any bytes of a block's length are samples, and the same ones as with others. */
static void
test_strangers_block(smlm_unit_t *unit)
{
	smlm_speech_gsm_decoder_t decoder;

	smlm_speech_gsm_decoder_begin(&decoder);
	for (size_t b = 0; b < SMLM_GSM_SOUNDS_STRANGE; b++) {
		uint8_t block[BYTES];

		for (size_t i = 0; i < BYTES; i++)
			block[i] = smlm_gsm_strange_byte(b * BYTES + i);
		check_played(unit, &decoder, block,
		    &smlm_gsm_strange_played[2 * b]);
	}
}

/*
 * A recording that ends in either frame of a block, at every count of its samples: the last
 * of them again to the frame's end, no byte behind the block, and the first frame alone is
 * played as it is in the whole block.
 */
static void
test_lengths(smlm_unit_t *unit)
{
	for (size_t count = 1; count <= FRAME; count++) {
		smlm_speech_gsm_encoder_t encoder, padding;
		smlm_speech_gsm_decoder_t decoder;
		int16_t said[FRAME], padded[FRAME], heard[SAMPLES], alone[SAMPLES];
		uint8_t block[BYTES], whole[BYTES];

		smlm_speech_gsm_encoder_begin(&encoder);
		smlm_speech_gsm_encoder_begin(&padding);
		for (size_t size = HALF; size <= BYTES; size += BYTES - HALF) {
			memset(&block[size == HALF ? 0 : HALF], 0xA5,
			    size == HALF ? BYTES : BYTES - HALF);
			say(said, 900, count);
			say(padded, 900, count);
			for (size_t i = count; i < FRAME; i++)
				padded[i] = smlm_gsm_sound(900 + count - 1);
			CHECK_SIZE(unit, smlm_speech_gsm_encode(&encoder, said,
			    count, block, size == HALF ? 0 : HALF), size);
			smlm_speech_gsm_encode(&padding, padded, FRAME, whole,
			    size == HALF ? 0 : HALF);
			SMLM_CHECK(unit, memcmp(block, whole, size) == 0);
			for (size_t at = size; at < BYTES; at++)
				SMLM_CHECK_EQ(unit, block[at], 0xA5);
		}
		smlm_speech_gsm_decoder_begin(&decoder);
		smlm_speech_gsm_decode(&decoder, block, BYTES, heard);
		alone[FRAME] = 12345;
		smlm_speech_gsm_decoder_begin(&decoder);
		CHECK_SIZE(unit, smlm_speech_gsm_decode(&decoder, block, HALF,
		    alone), FRAME);
		SMLM_CHECK(unit, memcmp(heard, alone, sizeof(heard) / 2) == 0);
		SMLM_CHECK_EQ(unit, alone[FRAME], 12345);
	}
}

/* Behind a block that is missing a voice is soon what it was. */
static void
test_missing_block(smlm_unit_t *unit)
{
	smlm_speech_gsm_decoder_t whole, torn;
	int64_t power = 0, error = 0;

	smlm_speech_gsm_decoder_begin(&whole);
	smlm_speech_gsm_decoder_begin(&torn);
	for (size_t b = 0; b < SMLM_GSM_SOUNDS_VOICE; b++) {
		int16_t right[SAMPLES], heard[SAMPLES];

		smlm_speech_gsm_decode(&whole, smlm_gsm_made[b], BYTES, right);
		if (b < 2)
			continue;
		smlm_speech_gsm_decode(&torn, smlm_gsm_made[b], BYTES, heard);
		for (size_t i = 0; i < SAMPLES && b >= 4; i++) {
			int64_t off = heard[i] - right[i];

			power += (int64_t)right[i] * right[i];
			error += off * off;
		}
	}
	SMLM_CHECK(unit, power > 0 && error * 100 < power);
}

/* A count that no frame has, and a block that is no first frame, are left as they are. */
static void
test_no_frame(smlm_unit_t *unit)
{
	static int16_t said[2 * FRAME];
	smlm_speech_gsm_encoder_t encoder;
	uint8_t block[BYTES] = { 7 };

	smlm_speech_gsm_encoder_begin(&encoder);
	CHECK_SIZE(unit, smlm_speech_gsm_encode(&encoder, said, 0, block, 0), 0);
	CHECK_SIZE(unit, smlm_speech_gsm_encode(&encoder, said, FRAME + 1, block,
	    0), 0);
	for (size_t size = 1; size <= BYTES; size++)
		if (size != HALF)
			CHECK_SIZE(unit, smlm_speech_gsm_encode(&encoder, said,
			    FRAME, block, size), 0);
	SMLM_CHECK_EQ(unit, block[0], 7);
}

/* A block that ended with its first frame leaves the next one whole. */
static void
test_short_block_between(smlm_unit_t *unit)
{
	smlm_speech_gsm_encoder_t encoder;
	smlm_speech_gsm_decoder_t decoder;

	smlm_speech_gsm_encoder_begin(&encoder);
	smlm_speech_gsm_decoder_begin(&decoder);
	for (size_t frame = 0; frame < 5; frame++) {
		static uint8_t block[BYTES];
		bool is_second = frame == 2 || frame == 4;
		int16_t said[FRAME], heard[SAMPLES];
		size_t size;

		say(said, frame * FRAME, FRAME);
		size = smlm_speech_gsm_encode(&encoder, said, FRAME, block,
		    is_second ? HALF : 0);
		if (frame == 1 || frame == 3)
			continue;
		smlm_speech_gsm_decode(&decoder, block, size, heard);
		SMLM_CHECK_EQ(unit,
		    smlm_gsm_digest(&heard[is_second ? FRAME : 0], FRAME),
		    smlm_gsm_played[frame]);
	}
}

static void
test_no_block(smlm_unit_t *unit)
{
	static const uint8_t bytes[2 * BYTES];
	smlm_speech_gsm_decoder_t decoder;
	int16_t samples[SAMPLES] = { 7 };

	smlm_speech_gsm_decoder_begin(&decoder);
	for (size_t size = 0; size <= sizeof(bytes); size++) {
		if (size == HALF || size == BYTES)
			continue;
		CHECK_SIZE(unit, smlm_speech_gsm_samples(size), 0);
		CHECK_SIZE(unit, smlm_speech_gsm_decode(&decoder, bytes, size,
		    samples), 0);
	}
	SMLM_CHECK_EQ(unit, samples[0], 7);
}

/* Every committed finding of the fuzz target replays without an abort. */
static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1u << 12];
	char path[1024];
	struct dirent *entry;
	FILE *file;
	DIR *dir = opendir(SMLM_FUZZ_SPEECH_GSM_FINDINGS);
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
		    SMLM_FUZZ_SPEECH_GSM_FINDINGS, entry->d_name);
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
		smlm_fuzz_speech_gsm(input, size);
	}
	closedir(dir);
}

/* All blocks in a row, taken for bytes and for samples, keep the target's promises. */
static void
test_blocks_fuzz(smlm_unit_t *unit)
{
	(void)unit;
	smlm_fuzz_speech_gsm(&smlm_gsm_made[0][0], sizeof(smlm_gsm_made));
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_made_as_others),
	SMLM_UNIT_CASE(test_played_as_others),
	SMLM_UNIT_CASE(test_strangers_block),
	SMLM_UNIT_CASE(test_lengths),
	SMLM_UNIT_CASE(test_missing_block),
	SMLM_UNIT_CASE(test_no_frame),
	SMLM_UNIT_CASE(test_short_block_between),
	SMLM_UNIT_CASE(test_no_block),
	SMLM_UNIT_CASE(test_findings_replay),
	SMLM_UNIT_CASE(test_blocks_fuzz),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
