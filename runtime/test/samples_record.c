/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the driver of a microphone (ports/pins/samples_input.c) records, over hardware that
 * the test plays, and what it makes of a voice (voice.c).  The test hears each run as the
 * driver does and keeps the levels that a recording has of them, by their place in it, so
 * it knows of each block and each loss what it must be.
 * SMLM_SAMPLES_SOURCE is the driver's source, or one with a fault planted in it.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "unit.h"

#include SMLM_SAMPLES_SOURCE

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum { RUN = SMLM_SAMPLES_HEARD_RUN, HALF = SMLM_VOICE_RUN, SETTLING = 2, FACTOR = 8,
	BLOCK = SMLM_SPEECH_BLOCK_SAMPLES, BYTES = SMLM_SPEECH_BLOCK_BYTES,
	BLOCKS = SMLM_SAMPLES_HEARD_BLOCKS, A_MILLISECOND = SMLM_SPEECH_A_SECOND / 1000,
	LONGEST = 64 * 1024 };

/* What a take answers beside a block. */
typedef enum { A_BLOCK, NONE_YET, A_LOSS, NO_MORE, ANOTHER } taken_t;

static const double tau = 6.283185307179586;

static struct {
	uint32_t	starts, stops, next, settling;
	bool		runs;
} hardware;

static smlm_samples_input_t	input;
static smlm_ready_t		ready;

/* The recording as the test hears it, and how much of it the program has. */
static struct {
	smlm_voice_t	voice;
	int16_t		levels[LONGEST];
	bool		is_missing[LONGEST];
	uint32_t	length, heard, taken;
} known;

/* What the last take was lent, or told that it lacks. */
static uint8_t		block[BYTES];
static uint32_t		block_bytes, lost;

static void
hardware_open(smlm_samples_input_t *of)
{
	(void)of;
}

static void
hardware_start(smlm_samples_input_t *of)
{
	(void)of;
	hardware.runs = true;
	hardware.next = 0;
	hardware.settling = SETTLING;
	hardware.starts++;
}

static void
hardware_stop(smlm_samples_input_t *of)
{
	(void)of;
	hardware.runs = false;
	hardware.stops++;
}

static uint32_t
hardware_lock(void)
{
	return (0);
}

static void
hardware_unlock(uint32_t before)
{
	(void)before;
}

static const smlm_samples_source_t source = { .settling_runs = SETTLING,
	.least_decibels = 34, .greatest_factor = FACTOR, .open = hardware_open,
	.start = hardware_start, .stop = hardware_stop, .lock = hardware_lock,
	.unlock = hardware_unlock };

static uint32_t
listen(uint32_t what)
{
	return ((uint32_t)smlm_samples_input_calls[LISTEN](&input, what, 0, 0));
}

/* Begins a recording of so many thousandths of a second, in the driver and here. */
static uint32_t
record_for(uint32_t length)
{
	known.length = length * A_MILLISECOND;
	known.heard = 0;
	known.taken = 0;
	smlm_voice_begin(&known.voice, FACTOR);
	return ((uint32_t)smlm_samples_input_calls[RECORD](&input, length, 0, 0));
}

/* The hardware writes a run and reports it, and the test hears it. */
static void
hear(const int16_t run[RUN])
{
	int16_t levels[HALF];

	if (!hardware.runs)
		return;
	memcpy(input.runs[hardware.next], run, RUN * sizeof(run[0]));
	if (hardware.settling > 0) {
		hardware.settling--;
	} else if (known.heard < known.length) {
		smlm_voice_make(&known.voice, FACTOR, run, levels);
		for (uint32_t i = 0; i < HALF && known.heard < known.length; i++) {
			known.is_missing[known.heard] = false;
			known.levels[known.heard++] = levels[i];
		}
	}
	smlm_samples_heard(&input, input.runs[hardware.next]);
	hardware.next = (hardware.next + 1) % SMLM_SAMPLES_HEARD_RUNS;
}

static void
miss(uint32_t runs)
{
	if (!hardware.runs)
		return;
	if (hardware.settling == 0)
		for (uint32_t i = 0; i < runs * HALF && known.heard < known.length; i++)
			known.is_missing[known.heard++] = true;
	smlm_samples_missed(&input, runs);
}

static int16_t
any_level(void)
{
	return ((int16_t)(rand() % 4000 - 1000));
}

static void
hear_anything(void)
{
	int16_t run[RUN];

	for (uint32_t i = 0; i < RUN; i++)
		run[i] = any_level();
	hear(run);
}

static taken_t
open_take(smlm_lent_t *lent)
{
	const uint64_t answer = smlm_samples_input_scopes[TAKE].open(&input, 0, 0, 0,
	    lent);

	switch ((uint32_t)answer) {
	case 0:
		return (A_BLOCK);
	case SMLM_KINDS_ERROR_Samples_input_take_Empty:
		return (NONE_YET);
	case SMLM_KINDS_ERROR_Samples_input_take_Lost:
		lost = (uint32_t)(answer >> 32);
		return (A_LOSS);
	case SMLM_KINDS_ERROR_Samples_input_take_Over:
		return (NO_MORE);
	default:
		return (ANOTHER);
	}
}

static taken_t
take(void)
{
	smlm_lent_t lent = { 0 };
	const taken_t taken = open_take(&lent);

	if (taken == A_BLOCK) {
		block_bytes = lent.length;
		memcpy(block, lent.bytes, lent.length);
		smlm_samples_input_scopes[TAKE].close(&input, lent.length);
	}
	return (taken);
}

/* How many levels the recording has from there on, up to a whole block or to its end. */
static uint32_t
levels_from(uint32_t from)
{
	return (known.length - from < BLOCK ? known.length - from : BLOCK);
}

/*
 * Whether the block that was taken has the next levels, none of which is missing: as many
 * as it is to have, or up to seven more at the end, the first one exactly and the others
 * as near as its form has them.
 */
static bool
is_next(void)
{
	const uint32_t count = levels_from(known.taken);
	const int16_t *const levels = &known.levels[known.taken];
	int16_t played[BLOCK];
	smlm_speech_decoder_t decoder;
	uint32_t has;
	double off = 0, strong = 1;

	smlm_speech_decoder_begin(&decoder);
	has = (uint32_t)smlm_speech_decode(&decoder, block, block_bytes, played);
	if (has < count || has >= count + 8 || known.taken + count > known.heard ||
	    played[0] != levels[0])
		return (false);
	for (uint32_t i = 0; i < count; i++) {
		if (known.is_missing[known.taken + i])
			return (false);
		off += pow(played[i] - levels[i], 2);
		strong += pow(levels[i], 2);
	}
	known.taken += count;
	return (count < 64 || off < strong);
}

static bool
was_told(void)
{
	const bool was = ready.signaled != 0;

	ready.signaled = 0;
	return (was);
}

static void
renew(void)
{
	memset(&hardware, 0, sizeof(hardware));
	memset(&input, 0, sizeof(input));
	ready.signaled = 0;
	srand(1);
	smlm_samples_input_configure((void *)(uintptr_t)&source, &ready, &input, NULL, NULL,
	    SMLM_KINDS_END_Samples_input_drop);
}

static void
settle(void)
{
	while (hardware.settling > 0)
		hear_anything();
}

/* ------------------------------------------------------------- the voice */

/* The strongest level that a tone gives, once it has lasted for so many runs. */
static int32_t
loudest_of_tone(smlm_voice_t *voice, double strength, double hertz, double middle,
    uint32_t runs)
{
	int32_t loudest = 0;

	for (uint32_t run = 0; run < runs; run++) {
		int16_t heard[RUN], said[HALF];

		for (uint32_t i = 0; i < RUN; i++)
			heard[i] = (int16_t)lround(middle + strength *
			    sin(tau * hertz * (run * RUN + i) / SMLM_SAMPLES_HEARD_A_SECOND));
		smlm_voice_make(voice, FACTOR, heard, said);
		loudest = 0;
		for (uint32_t i = 0; i < HALF; i++)
			loudest = abs(said[i]) > loudest ? abs(said[i]) : loudest;
	}
	return (loudest);
}

/* The loudest, and what it was forgotten by within a run. */
enum { LOUD_AT_MOST = SMLM_VOICE_LOUDEST + SMLM_VOICE_LOUDEST / 100 };

static bool
is_about(int32_t is, double wanted)
{
	return (fabs(is - wanted) <= 0.03 * wanted + 2);
}

/* The level of rest is nothing heard, from the first run on. */
static void
test_rest_is_silent(smlm_unit_t *unit)
{
	static const double middles[] = { 0, 7700, -7700, 32767, -32768 };
	smlm_voice_t voice;

	for (uint32_t i = 0; i < COUNT(middles); i++) {
		smlm_voice_begin(&voice, FACTOR);
		SMLM_CHECK_EQ(unit, loudest_of_tone(&voice, 0, 500, middles[i], 2), 0);
	}
}

/* What the way around rest makes of a tone of 1,030 Hz. */
static const double high_pass = 1.084;

/* A tone is FACTOR times as strong, or at the loudest that a voice may be. */
static void
test_factor(smlm_unit_t *unit)
{
	smlm_voice_t voice;

	smlm_voice_begin(&voice, FACTOR);
	SMLM_CHECK(unit, is_about(loudest_of_tone(&voice, 100, 1030, 7700, 20),
	    800 * high_pass));
	SMLM_CHECK(unit, is_about(loudest_of_tone(&voice, 2000, 1030, 7700, 20),
	    16000 * high_pass));
	SMLM_CHECK(unit, is_about(loudest_of_tone(&voice, 7000, 1030, 7700, 20),
	    SMLM_VOICE_LOUDEST));
	SMLM_CHECK(unit, is_about(loudest_of_tone(&voice, 24000, 1030, 7700, 20),
	    SMLM_VOICE_LOUDEST));
}

/* A voice that is suddenly loud is never above the loudest; the factor then returns. */
static void
test_factor_returns(smlm_unit_t *unit)
{
	smlm_voice_t voice;

	smlm_voice_begin(&voice, FACTOR);
	SMLM_CHECK(unit, is_about(loudest_of_tone(&voice, 100, 1030, 0, 5), 800 * high_pass));
	for (uint32_t i = 0; i < 4; i++)
		SMLM_CHECK(unit, loudest_of_tone(&voice, 20000, 1030, 0, 1) <= LOUD_AT_MOST);
	SMLM_CHECK(unit, loudest_of_tone(&voice, 100, 1030, 0, 4) < 400);
	SMLM_CHECK(unit, is_about(loudest_of_tone(&voice, 100, 1030, 0, 400),
	    800 * high_pass));
}

/* A hum of 50 Hz loses most of its strength, and a voice none. */
static void
test_hum_is_taken_off(smlm_unit_t *unit)
{
	smlm_voice_t voice;

	smlm_voice_begin(&voice, FACTOR);
	SMLM_CHECK(unit, loudest_of_tone(&voice, 1000, 50, 0, 100) < 8000 / 6);
	smlm_voice_begin(&voice, FACTOR);
	SMLM_CHECK(unit, loudest_of_tone(&voice, 1000, 1030, 0, 100) > 8000 * 0.93);
}

/* A tone that the recording's rate has no place for does not come back as another. */
static void
test_hiss_is_taken_off(smlm_unit_t *unit)
{
	static const double hisses[] = { 5000, 5500, 6030, 7000, 7600 };
	smlm_voice_t voice;

	for (uint32_t i = 0; i < COUNT(hisses); i++) {
		smlm_voice_begin(&voice, FACTOR);
		SMLM_CHECK(unit, loudest_of_tone(&voice, 1000, hisses[i], 0, 20) <
		    8000 * high_pass / 40);
	}
}

/* No samples make a level louder than the loudest, whatever they are. */
static void
test_any_samples(smlm_unit_t *unit)
{
	smlm_voice_t voice;
	int16_t heard[RUN], said[HALF];

	srand(2);
	smlm_voice_begin(&voice, 255);
	for (uint32_t run = 0; run < 2000; run++) {
		for (uint32_t i = 0; i < RUN; i++)
			heard[i] = (run / 8 % 2 == 0 ? rand() % 2 == 0 : i / 8 % 2 == 0) ?
			    INT16_MAX : INT16_MIN;
		smlm_voice_make(&voice, 255, heard, said);
		for (uint32_t i = 0; i < HALF; i++)
			SMLM_CHECK(unit, abs(said[i]) <= LOUD_AT_MOST);
	}
}

/* -------------------------------------------------------- the recording */

/* A recording of each length is as long as it was asked for, and then the input rests. */
static void
test_lengths(smlm_unit_t *unit)
{
	static const uint32_t lengths[] = { 1, 8, 9, 30, 31, 241, 1000, 4000 };

	for (uint32_t i = 0; i < COUNT(lengths); i++) {
		uint32_t runs = 0;
		taken_t taken;

		renew();
		SMLM_CHECK_EQ(unit, take(), NO_MORE);
		SMLM_CHECK_EQ(unit, record_for(lengths[i]), 0);
		settle();
		do {
			while ((taken = take()) == A_BLOCK)
				SMLM_CHECK(unit, is_next());
			if (taken == NONE_YET) {
				hear_anything();
				runs++;
			}
		} while (taken == NONE_YET && runs < 1000);
		SMLM_CHECK_EQ(unit, taken, NO_MORE);
		SMLM_CHECK_EQ(unit, known.taken, lengths[i] * A_MILLISECOND);
		SMLM_CHECK_EQ(unit, runs, (lengths[i] + 7) / 8);
		SMLM_CHECK_EQ(unit, hardware.stops, 1);
		SMLM_CHECK(unit, !hardware.runs);
	}
	SMLM_CHECK_EQ(unit, record_for(0), 0);
	SMLM_CHECK(unit, !hardware.runs);
	SMLM_CHECK_EQ(unit, take(), NO_MORE);
	SMLM_CHECK_EQ(unit, record_for(UINT32_MAX),
	    SMLM_KINDS_ERROR_Samples_input_record_Range);
}

/* A program that is away for as long as the room lasts loses nothing. */
static void
test_late(smlm_unit_t *unit)
{
	uint32_t blocks = 0;

	renew();
	(void)record_for(1000);
	settle();
	while (known.heard + HALF < (BLOCKS + 1) * BLOCK)
		hear_anything();
	while (take() == A_BLOCK) {
		SMLM_CHECK(unit, is_next());
		blocks++;
	}
	SMLM_CHECK_EQ(unit, blocks, BLOCKS);
	SMLM_CHECK_EQ(unit, take(), NONE_YET);
}

/* One that is away for longer is told what it lacks behind what it has, and goes on. */
static void
test_lost(smlm_unit_t *unit)
{
	renew();
	(void)record_for(1000);
	settle();
	while (known.heard < (BLOCKS + 3) * BLOCK)
		hear_anything();
	for (uint32_t i = 0; i < BLOCKS; i++) {
		SMLM_CHECK_EQ(unit, take(), A_BLOCK);
		SMLM_CHECK(unit, is_next());
		for (uint32_t run = 0; i == 1 && run < 4; run++)
			hear_anything();
	}
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, lost, 4 * BLOCK);
	known.taken += lost;
	while (take() == NONE_YET)
		hear_anything();
	SMLM_CHECK(unit, is_next());
}

/* A recording that ends while the program is away ends in a loss, and then it is over. */
static void
test_lost_at_the_end(smlm_unit_t *unit)
{
	renew();
	(void)record_for(300);
	while (hardware.runs)
		hear_anything();
	(void)was_told();
	for (uint32_t i = 0; i < BLOCKS; i++) {
		SMLM_CHECK_EQ(unit, take(), A_BLOCK);
		SMLM_CHECK(unit, was_told());
	}
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, lost, 300 * A_MILLISECOND - BLOCKS * BLOCK);
	SMLM_CHECK(unit, was_told());
	SMLM_CHECK_EQ(unit, take(), NO_MORE);
}

/* What the hardware lost is told in its place, with what had not become a block yet. */
static void
test_missed(smlm_unit_t *unit)
{
	renew();
	(void)record_for(100);
	settle();
	for (uint32_t i = 0; i < 5; i++)
		hear_anything();
	miss(2);
	SMLM_CHECK_EQ(unit, take(), A_BLOCK);
	SMLM_CHECK(unit, is_next());
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, lost, 7 * HALF - BLOCK);
	known.taken += lost;
	for (uint32_t i = 0; i < 4; i++)
		hear_anything();
	SMLM_CHECK_EQ(unit, take(), A_BLOCK);
	SMLM_CHECK(unit, is_next());
	miss(100);
	SMLM_CHECK(unit, !hardware.runs);
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, known.taken + lost, 100 * A_MILLISECOND);
	SMLM_CHECK_EQ(unit, take(), NO_MORE);
}

/* A lent block stays as it is while others are made, and while another recording begins. */
static void
test_lent(smlm_unit_t *unit)
{
	smlm_lent_t lent, another;

	renew();
	(void)record_for(2000);
	settle();
	while (known.heard < 2 * BLOCK)
		hear_anything();
	SMLM_CHECK_EQ(unit, open_take(&lent), A_BLOCK);
	memcpy(block, lent.bytes, lent.length);
	SMLM_CHECK_EQ(unit, open_take(&another), NONE_YET);
	for (uint32_t i = 0; i < 2; i++) {
		for (uint32_t run = 0; run < 2 * BLOCKS * BLOCK / HALF; run++)
			hear_anything();
		SMLM_CHECK_EQ(unit, memcmp(block, lent.bytes, lent.length), 0);
		(void)listen(REST);
		SMLM_CHECK_EQ(unit, open_take(&another), NONE_YET);
		(void)record_for(1000);
	}
	settle();
	smlm_samples_input_scopes[TAKE].close(&input, lent.length);
	while (take() == NONE_YET)
		hear_anything();
	SMLM_CHECK(unit, is_next());
}

/* A rest, an end and a new recording each leave nothing of the one before. */
static void
test_forgotten(smlm_unit_t *unit)
{
	for (uint32_t way = 0; way < 3; way++) {
		smlm_lent_t lent;

		renew();
		(void)record_for(1000);
		settle();
		while (known.heard < (BLOCKS + 2) * BLOCK)
			hear_anything();
		(void)take();
		if (way == 0) {
			(void)listen(REST);
			SMLM_CHECK(unit, !hardware.runs);
			SMLM_CHECK_EQ(unit, take(), NO_MORE);
		} else if (way == 1) {
			SMLM_CHECK_EQ(unit, open_take(&lent), A_BLOCK);
			smlm_samples_input_reset(&input, SMLM_KINDS_END_Samples_input_drop);
			SMLM_CHECK(unit, !hardware.runs);
			(void)was_told();
			SMLM_CHECK_EQ(unit, take(), NO_MORE);
		}
		(void)record_for(100);
		SMLM_CHECK_EQ(unit, hardware.starts, way == 2 ? 1 : 2);
		SMLM_CHECK_EQ(unit, take(), NONE_YET);
		settle();
		while (take() == NONE_YET)
			hear_anything();
		SMLM_CHECK(unit, is_next());
	}
}

/* Whoever found nothing to take is told once of a block, of a loss and of the end. */
static void
test_told_of_blocks(smlm_unit_t *unit)
{
	renew();
	(void)record_for(64);
	settle();
	SMLM_CHECK_EQ(unit, take(), NONE_YET);
	for (uint32_t i = 0; i < 3; i++)
		hear_anything();
	SMLM_CHECK(unit, !was_told());
	hear_anything();
	SMLM_CHECK(unit, was_told());
	SMLM_CHECK_EQ(unit, take(), A_BLOCK);
	SMLM_CHECK(unit, !was_told());
	hear_anything();
	miss(1);
	SMLM_CHECK(unit, !was_told());
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK(unit, !was_told());
	SMLM_CHECK_EQ(unit, take(), NONE_YET);
	miss(1);
	SMLM_CHECK(unit, was_told());
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, take(), NONE_YET);
	hear_anything();
	SMLM_CHECK(unit, was_told());
	SMLM_CHECK_EQ(unit, take(), A_BLOCK);
	SMLM_CHECK(unit, was_told());
	SMLM_CHECK_EQ(unit, take(), NO_MORE);
}

/* A rest and a recording of no length end another, and who waited for that is told. */
static void
test_told_of_a_drop(smlm_unit_t *unit)
{
	for (uint32_t is_rest = 0; is_rest < 2; is_rest++) {
		renew();
		(void)record_for(64);
		SMLM_CHECK_EQ(unit, take(), NONE_YET);
		if (is_rest > 0)
			(void)listen(REST);
		else
			(void)record_for(0);
		SMLM_CHECK(unit, was_told());
		SMLM_CHECK_EQ(unit, take(), NO_MORE);
	}
}

/* It measures while it records, and being asked to measure takes nothing of a recording. */
static void
test_measures_too(smlm_unit_t *unit)
{
	renew();
	(void)record_for(200);
	settle();
	hear_anything();
	SMLM_CHECK_EQ(unit, listen(MEASURE), 0);
	SMLM_CHECK_EQ(unit, hardware.starts, 1);
	SMLM_CHECK_EQ(unit, (uint32_t)smlm_samples_input_calls[LOUDNESS](&input, 0, 0, 0), 0);
	while (take() == NONE_YET)
		hear_anything();
	SMLM_CHECK(unit, is_next());
}

/* Takes at random times, runs lost at random times: each level is in a block or a loss. */
static void
test_record_at_random(smlm_unit_t *unit)
{
	uint32_t losses = 0;

	renew();
	for (uint32_t i = 0; i < 300; i++) {
		taken_t taken;

		(void)record_for((uint32_t)rand() % 2000);
		while ((taken = take()) != NO_MORE) {
			for (uint32_t runs = (uint32_t)rand() % (rand() % 8 == 0 ? 60 : 8);
			    runs > 0; runs--)
				hear_anything();
			if (rand() % 40 == 0)
				miss(1 + (uint32_t)rand() % 3);
			if (taken == A_LOSS) {
				known.taken += lost;
				losses++;
			} else if (taken == A_BLOCK && !is_next()) {
				SMLM_CHECK_EQ(unit, i, UINT32_MAX);
				return;
			}
		}
		SMLM_CHECK_EQ(unit, known.taken, known.length);
	}
	SMLM_CHECK(unit, losses > 50);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_rest_is_silent),
		SMLM_UNIT_CASE(test_factor),
		SMLM_UNIT_CASE(test_factor_returns),
		SMLM_UNIT_CASE(test_hum_is_taken_off),
		SMLM_UNIT_CASE(test_hiss_is_taken_off),
		SMLM_UNIT_CASE(test_any_samples),
		SMLM_UNIT_CASE(test_lengths),
		SMLM_UNIT_CASE(test_late),
		SMLM_UNIT_CASE(test_lost),
		SMLM_UNIT_CASE(test_lost_at_the_end),
		SMLM_UNIT_CASE(test_missed),
		SMLM_UNIT_CASE(test_lent),
		SMLM_UNIT_CASE(test_forgotten),
		SMLM_UNIT_CASE(test_told_of_blocks),
		SMLM_UNIT_CASE(test_told_of_a_drop),
		SMLM_UNIT_CASE(test_measures_too),
		SMLM_UNIT_CASE(test_record_at_random),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
