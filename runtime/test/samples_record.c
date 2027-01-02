/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the driver of a microphone (ports/pins/samples_input.c) records, over hardware that
 * the test plays, and what it makes of a voice (voice.c).  The test hears each run as the
 * driver does and keeps the levels that a recording has of them, by their place in it, so
 * it knows of each block and each loss what it must be.  What holds of a recording holds by
 * either codec, and the blocks of the denser one are those that the codec makes of the same
 * levels, a frame at once.
 * SMLM_SAMPLES_SOURCE is the driver's source, or one with a fault planted in it.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "speech_gsm_whole.h"
#include "unit.h"

#include SMLM_SAMPLES_SOURCE

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum { RUN = SMLM_SAMPLES_HEARD_RUN, HALF = SMLM_VOICE_RUN, SETTLING = 2, FACTOR = 8, HISS = 3,
	BYTES = SMLM_SPEECH_BLOCK_BYTES, FRAME = SMLM_SPEECH_GSM_FRAME_SAMPLES,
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

/* The codec that records: its number, and the levels of a full block and of what is coded at
 * once, which is lost whole where the room is full. */
typedef struct {
	int64_t		codec;
	uint32_t	block, frame;
} form_t;

static const form_t forms[] = {
	{ PLAIN, SMLM_SPEECH_BLOCK_SAMPLES, SMLM_SPEECH_BLOCK_SAMPLES },
	{ DENSE, SMLM_SPEECH_GSM_BLOCK_SAMPLES, FRAME },
};
static const form_t		*form = &forms[0];

/* The recording as the test hears it, and how much of it the program has. */
static struct {
	smlm_speech_gsm_encoder_t encoder;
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
	.least_decibels = 34, .greatest_factor = FACTOR, .most_hiss = HISS, .open = hardware_open,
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
	smlm_voice_begin(&known.voice, FACTOR, HISS);
	smlm_speech_gsm_encoder_begin(&known.encoder);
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

/* Whether all of the count levels from there on were heard. */
static bool
is_whole(uint32_t from, uint32_t count)
{
	for (uint32_t i = from; i < from + count; i++)
		if (i >= known.heard || known.is_missing[i])
			return (false);
	return (true);
}

/*
 * Whether the block is what the codec makes of the next levels: two frames, or the first alone
 * where the recording ends behind it or some of the second's levels are missing.
 */
static bool
is_next_dense(void)
{
	const uint32_t frames = block_bytes == SMLM_SPEECH_GSM_BLOCK_BYTES ? 2 : 1;
	uint8_t coded[SMLM_SPEECH_GSM_BLOCK_BYTES] = { 0 };
	size_t bytes = 0;

	for (uint32_t i = 0; i < frames; i++) {
		const uint32_t left = known.length - known.taken;
		const uint32_t count = left < FRAME ? left : FRAME;
		int16_t levels[FRAME];

		if (!is_whole(known.taken, count))
			return (false);
		memcpy(levels, &known.levels[known.taken], count * sizeof(levels[0]));
		bytes = smlm_gsm_code(&known.encoder, levels, count, coded, bytes);
		known.taken += count;
	}
	return (bytes == block_bytes && memcmp(block, coded, bytes) == 0 &&
	    (frames == 2 || known.taken == known.length || !is_whole(known.taken, FRAME)));
}

/* How many levels the recording has from there on, up to a whole block or to its end. */
static uint32_t
levels_from(uint32_t from)
{
	return (known.length - from < form->block ? known.length - from : form->block);
}

/*
 * Whether the block that was taken has the next levels, none of which is missing: as many
 * as it is to have, or up to seven more at the end, the first one exactly and the others
 * as near as its form has them.
 */
static bool
is_next_plain(void)
{
	const uint32_t count = levels_from(known.taken);
	const int16_t *const levels = &known.levels[known.taken];
	int16_t played[SMLM_SPEECH_BLOCK_SAMPLES];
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
is_next(void)
{
	return (form->codec == DENSE ? is_next_dense() : is_next_plain());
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
	smlm_samples_input_configure((void *)(uintptr_t)&source, &ready, &input, &form->codec, NULL,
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
enum { LOUD_AT_MOST = SMLM_VOICE_LOUDEST + SMLM_VOICE_LOUDEST / 100,
	CLEANED_AT_MOST = SMLM_VOICE_LOUDEST_CLEANED + SMLM_VOICE_LOUDEST_CLEANED / 15 };
static_assert(CLEANED_AT_MOST <= INT16_MAX, "no level is cut off");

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
		smlm_voice_begin(&voice, FACTOR, 0);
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

	smlm_voice_begin(&voice, FACTOR, 0);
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

	smlm_voice_begin(&voice, FACTOR, 0);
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

	smlm_voice_begin(&voice, FACTOR, 0);
	SMLM_CHECK(unit, loudest_of_tone(&voice, 1000, 50, 0, 100) < 8000 / 6);
	smlm_voice_begin(&voice, FACTOR, 0);
	SMLM_CHECK(unit, loudest_of_tone(&voice, 1000, 1030, 0, 100) > 8000 * 0.93);
}

/* A tone that the recording's rate has no place for does not come back as another. */
static void
test_hiss_is_taken_off(smlm_unit_t *unit)
{
	static const double hisses[] = { 5000, 5500, 6030, 7000, 7600 };
	smlm_voice_t voice;

	for (uint32_t i = 0; i < COUNT(hisses); i++) {
		smlm_voice_begin(&voice, FACTOR, 0);
		SMLM_CHECK(unit, loudest_of_tone(&voice, 1000, hisses[i], 0, 20) <
		    8000 * high_pass / 40);
	}
}

/* No samples make a level louder than the loudest, whatever they are. */
static void
any_samples(smlm_unit_t *unit, uint32_t most_hiss, int32_t at_most)
{
	smlm_voice_t voice;
	int16_t heard[RUN], said[HALF];

	srand(2);
	smlm_voice_begin(&voice, SMLM_VOICE_GREATEST_FACTOR, most_hiss);
	for (uint32_t run = 0; run < 2000; run++) {
		for (uint32_t i = 0; i < RUN; i++)
			heard[i] = (run / 8 % 2 == 0 ? rand() % 2 == 0 : i / 8 % 2 == 0) ?
			    INT16_MAX : INT16_MIN;
		smlm_voice_make(&voice, SMLM_VOICE_GREATEST_FACTOR, heard, said);
		for (uint32_t i = 0; i < HALF; i++)
			SMLM_CHECK(unit, abs(said[i]) <= at_most);
	}
}

static void
test_any_samples(smlm_unit_t *unit)
{
	any_samples(unit, 0, LOUD_AT_MOST);
	any_samples(unit, 1, CLEANED_AT_MOST);
	any_samples(unit, INT16_MAX, CLEANED_AT_MOST);
}

/* ---------------------------------------------------------------- its hiss */

/*
 * A converter as noisy as one that was measured: most of its hiss is white, 9 parts of 100 are
 * the lines of an LED matrix and 5 are of what is done once a run.
 */
enum { MOST_HISS = 16, LOUD_FACTOR = 384, LOW_FACTOR = 32, A_SECOND = 125 };
static const double matrix = 323.56, each_run = 125;

typedef struct {
	double		hiss;		/* the root of its mean square */
	double		tone, hertz;	/* strength of a steady tone */
	double		voice;		/* and of a voice, which speaks or not */
	bool		clicks;
	uint32_t	factor;		/* the greatest */
	uint32_t	at;		/* samples */
	uint32_t	chance;
	smlm_voice_t	heard_by;
} room_t;

static double
white(room_t *room)
{
	double sum = 0;

	for (uint32_t i = 0; i < 12; i++) {
		room->chance = room->chance * 1664525 + 1013904223;
		sum += room->chance / 4294967296.0 - 0.5;
	}
	return (sum);
}

/* The notes of a voice of 140 hertz, strongest about 560 and 2,240 hertz, of strength 1. */
static double
voice_at(double t)
{
	double sum = 0;

	for (uint32_t i = 3; i < 25; i++) {
		const double hertz = 140 * i;
		const double near_low = (hertz - 560) / 200, near_high = (hertz - 2240) / 400;

		sum += (1 / (1 + near_low * near_low) + 0.4 / (1 + near_high * near_high)) *
		    sin(tau * hertz * t + i * i);
	}
	return (sum / 1.2);
}

static int16_t
sample_of(room_t *room)
{
	const double t = (double)room->at++ / SMLM_SAMPLES_HEARD_A_SECOND;
	double level = 7700 + room->tone * sin(tau * room->hertz * t) + room->voice * voice_at(t);

	level += room->hiss * (sqrt(0.86) * white(room) + sqrt(2 * 0.06) * sin(tau * matrix * 3 * t) +
	    sqrt(2 * 0.03) * sin(tau * matrix * 7 * t) + sqrt(2 * 0.05) * sin(tau * each_run * 8 * t));
	if (room->clicks)
		level += 300 * sin(tau * 900 * t);
	return ((int16_t)lround(level));
}

/* What is made of the room for so many runs: the root of its mean square, and its loudest. */
typedef struct {
	double	strength;
	int32_t	loudest;
} made_t;

static made_t
listen_to(room_t *room, uint32_t runs)
{
	made_t made = { 0 };

	for (uint32_t run = 0; run < runs; run++) {
		int16_t heard[RUN], said[HALF];

		for (uint32_t i = 0; i < RUN; i++)
			heard[i] = sample_of(room);
		smlm_voice_make(&room->heard_by, room->factor, heard, said);
		for (uint32_t i = 0; i < HALF; i++) {
			made.strength += (double)said[i] * said[i];
			made.loudest = abs(said[i]) > made.loudest ? abs(said[i]) : made.loudest;
		}
	}
	made.strength = sqrt(made.strength / (runs * HALF));
	return (made);
}

/* A room whose converter hisses, in which a second has passed. */
static room_t
room_of(double hiss, uint32_t most_hiss, uint32_t factor)
{
	room_t room = { .hiss = hiss, .chance = 7, .factor = factor };

	smlm_voice_begin(&room.heard_by, factor, most_hiss);
	(void)listen_to(&room, A_SECOND);
	return (room);
}

static double
decibels(double a, double b)
{
	return (20 * log10(a / b));
}

/* Words stand far above the pauses between them, loud, and none of it is cut off. */
static void
test_words_and_pauses(smlm_unit_t *unit)
{
	static const double hisses[] = { 8, 14 };

	for (uint32_t i = 0; i < COUNT(hisses); i++) {
		room_t room = room_of(hisses[i], MOST_HISS, LOUD_FACTOR);
		room_t plain = room_of(hisses[i], 0, LOUD_FACTOR);

		for (uint32_t word = 0; word < 4; word++) {
			made_t said, paused, was_said, was_paused;

			plain.voice = room.voice = 60;
			said = listen_to(&room, 50);
			was_said = listen_to(&plain, 50);
			plain.voice = room.voice = 0;
			(void)listen_to(&room, 5);
			(void)listen_to(&plain, 5);
			paused = listen_to(&room, 45);
			was_paused = listen_to(&plain, 45);
			SMLM_CHECK(unit, decibels(said.strength, paused.strength) >= 29);
			SMLM_CHECK(unit, decibels(was_said.strength, was_paused.strength) < 20);
			SMLM_CHECK(unit, said.strength >= 7000);
			SMLM_CHECK(unit, said.loudest <= CLEANED_AT_MOST);
		}
	}
}

/*
 * What a converter without hiss says is not touched: these are the levels that were made
 * before any was cleaned, of whistles of changing strength with a little noise.
 */
static void
test_quiet_is_as_heard(smlm_unit_t *unit)
{
	smlm_voice_t voice;
	uint32_t digest = 2166136261, chance = 1;

	smlm_voice_begin(&voice, 29, 0);
	for (uint32_t run = 0; run < 1000; run++) {
		const int32_t strength = (int32_t)(run * 37 % 600);
		int16_t heard[RUN], said[HALF];

		for (uint32_t i = 0; i < RUN; i++) {
			chance = chance * 1664525 + 1013904223;
			heard[i] = (int16_t)(300 + (i / 8 % 2 == 0 ? strength : -strength) +
			    (int32_t)(chance >> 28));
		}
		smlm_voice_make(&voice, 29, heard, said);
		for (uint32_t i = 0; i < HALF; i++)
			digest = (digest ^ (uint16_t)said[i]) * 16777619;
	}
	SMLM_CHECK_EQ(unit, digest, 3222931037u);
}

/* A weak tone is heard whole behind a converter that hisses less than it could. */
static void
test_hiss_is_learned(smlm_unit_t *unit)
{
	const double whole = 12 * (double)LOUD_FACTOR / sqrt(2);
	room_t quiet = room_of(2, MOST_HISS, LOUD_FACTOR);
	double strength;

	quiet.hertz = 1700;
	quiet.tone = 12;
	strength = listen_to(&quiet, 50).strength;
	SMLM_CHECK(unit, strength > 0.8 * whole);
}

/* A pause at the end of a long recording is as quiet as at its beginning. */
static void
test_hiss_stays_known(smlm_unit_t *unit)
{
	room_t room = room_of(14, MOST_HISS, LOUD_FACTOR);
	const made_t early = listen_to(&room, 2 * A_SECOND);
	made_t late;

	(void)listen_to(&room, 40 * A_SECOND);
	late = listen_to(&room, 2 * A_SECOND);
	SMLM_CHECK(unit, decibels(late.strength, early.strength) < 2);
}

/* A steady tone stays as it is, however long it lasts, with a factor that hides nothing. */
static void
test_tone_stays(smlm_unit_t *unit)
{
	static const double hertz[] = { 400, 500, 700, 1000, 1400, 2000, 2800, 3300 };
	static const double tones[] = { 80, 400 };

	for (uint32_t i = 0; i < COUNT(hertz); i++)
		for (uint32_t j = 0; j < COUNT(tones); j++) {
			room_t room = room_of(8, MOST_HISS, LOW_FACTOR);
			double least = INFINITY, most = 0;

			room.hertz = hertz[i];
			room.tone = tones[j];
			(void)listen_to(&room, 10);
			for (uint32_t k = 0; k < 40; k++) {
				const double strength = listen_to(&room, 25).strength;

				least = fmin(least, strength);
				most = fmax(most, strength);
			}
			SMLM_CHECK(unit, decibels(most, least) < 1.5);
		}
}

/* A click before a word does not hold the word down. */
static void
test_click_is_forgotten(smlm_unit_t *unit)
{
	double words[2];

	for (uint32_t i = 0; i < 2; i++) {
		room_t room = room_of(14, MOST_HISS, LOUD_FACTOR);

		room.clicks = i == 1;
		(void)listen_to(&room, 2);
		room.clicks = false;
		(void)listen_to(&room, 30);
		room.voice = 30;
		words[i] = listen_to(&room, 40).strength;
	}
	SMLM_CHECK(unit, decibels(words[0], words[1]) < 1);
}

/* What is far stronger than the hiss comes out as it is, AROUND levels later. */
static void
test_strong_is_whole(smlm_unit_t *unit)
{
	enum { AROUND = SMLM_VOICE_AROUND, FEW = 2 };
	smlm_voice_t cleaned, plain;
	int16_t later[AROUND + HALF] = { 0 };

	smlm_voice_begin(&cleaned, FEW, 1);
	smlm_voice_begin(&plain, FEW, 0);
	for (uint32_t run = 0; run < 200; run++) {
		int16_t heard[RUN], said[HALF];

		for (uint32_t i = 0; i < RUN; i++) {
			const double t = (double)(run * RUN + i) / SMLM_SAMPLES_HEARD_A_SECOND;

			heard[i] = (int16_t)lround(1200 * (sin(tau * 430 * t) + sin(tau * 790 * t) +
			    sin(tau * 1570 * t) + sin(tau * 2910 * t)));
		}
		memmove(later, later + HALF, AROUND * sizeof(later[0]));
		smlm_voice_make(&plain, FEW, heard, later + AROUND);
		smlm_voice_make(&cleaned, FEW, heard, said);
		for (uint32_t i = 0; i < HALF && run > 2; i++)
			SMLM_CHECK(unit, abs(said[i] - later[i]) <= 60);
	}
}

/* A tone that falls below the hiss goes evenly, and not at once where a run begins. */
static void
test_closes_evenly(smlm_unit_t *unit)
{
	enum { PIECE = 8 };
	smlm_voice_t voice;
	double before = 0;

	smlm_voice_begin(&voice, LOW_FACTOR, MOST_HISS);
	for (uint32_t run = 0; run < 12; run++) {
		const double strength = run < 4 ? 400 : 20;
		int16_t heard[RUN], said[HALF];

		for (uint32_t i = 0; i < RUN; i++)
			heard[i] = (int16_t)lround(strength * sin(tau * i / 8));
		smlm_voice_make(&voice, LOW_FACTOR, heard, said);
		for (uint32_t i = 0; i < HALF; i += PIECE) {
			double piece = 0;

			for (uint32_t j = i; j < i + PIECE; j++)
				piece += (double)said[j] * said[j];
			/* The run in which the tone itself falls is over. */
			if (run > 5)
				SMLM_CHECK(unit, decibels(sqrt(before), sqrt(piece)) < 2);
			before = piece;
		}
	}
}

/* A short sound in a pause, as a t or a k, keeps most of itself wherever in a run it begins. */
static void
test_word_begins(smlm_unit_t *unit)
{
	enum { BURST = 40, TIMES = 50 };

	for (uint32_t begins = 0; begins < RUN; begins += 16) {
		double strengths[2] = { 0 };

		for (uint32_t which = 0; which < 2; which++) {
			room_t room = room_of(which == 0 ? 0 : 10, which == 0 ? 0 : MOST_HISS, LOW_FACTOR);

			for (uint32_t run = 0; run < TIMES * 20; run++) {
				int16_t heard[RUN], said[HALF];

				for (uint32_t i = 0; i < RUN; i++) {
					const uint32_t in_burst = run % 20 * RUN + i - begins;

					heard[i] = sample_of(&room);
					if (in_burst < BURST)
						heard[i] += (int16_t)lround(60 * sin(tau * 2500 * in_burst /
						    SMLM_SAMPLES_HEARD_A_SECOND));
				}
				smlm_voice_make(&room.heard_by, LOW_FACTOR, heard, said);
				for (uint32_t i = 0; i < HALF && run % 20 >= 1 && run % 20 < 3; i++)
					strengths[which] += (double)said[i] * said[i];
			}
		}
		SMLM_CHECK(unit, decibels(sqrt(strengths[0]), sqrt(strengths[1])) < 4);
	}
}

/* Hiss behind a microphone that gave nothing at all for long is known again. */
static void
test_hiss_comes_back(smlm_unit_t *unit)
{
	room_t room = room_of(0, MOST_HISS, LOUD_FACTOR);
	double at_once;

	(void)listen_to(&room, 20 * A_SECOND);
	room.hiss = 14;
	at_once = listen_to(&room, 25).strength;
	(void)listen_to(&room, 8 * A_SECOND);
	SMLM_CHECK(unit, decibels(at_once, listen_to(&room, A_SECOND).strength) > 10);
}

/* -------------------------------------------------------- the recording */

/* A recording of each length is as long as it was asked for, and then the input rests. */
static void
lengths_are_kept(smlm_unit_t *unit)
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
late_loses_nothing(smlm_unit_t *unit)
{
	uint32_t blocks = 0;

	renew();
	(void)record_for(1000);
	settle();
	while (known.heard + HALF < BLOCKS * form->block + form->frame)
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
loss_is_told(smlm_unit_t *unit)
{
	renew();
	(void)record_for(1000);
	settle();
	while (known.heard < (BLOCKS + 3) * form->block)
		hear_anything();
	for (uint32_t i = 0; i < BLOCKS; i++) {
		SMLM_CHECK_EQ(unit, take(), A_BLOCK);
		SMLM_CHECK(unit, is_next());
		for (uint32_t run = 0; i == 1 && run < 4; run++)
			hear_anything();
	}
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, lost,
	    (known.heard - BLOCKS * form->block) / form->frame * form->frame);
	known.taken += lost;
	while (take() == NONE_YET)
		hear_anything();
	SMLM_CHECK(unit, is_next());
}

/* A recording that ends while the program is away ends in a loss, and then it is over. */
static void
loss_at_the_end(smlm_unit_t *unit)
{
	renew();
	(void)record_for(500);
	while (hardware.runs)
		hear_anything();
	(void)was_told();
	for (uint32_t i = 0; i < BLOCKS; i++) {
		SMLM_CHECK_EQ(unit, take(), A_BLOCK);
		SMLM_CHECK(unit, was_told());
	}
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, lost, 500 * A_MILLISECOND - BLOCKS * form->block);
	SMLM_CHECK(unit, was_told());
	SMLM_CHECK_EQ(unit, take(), NO_MORE);
}

/* What the hardware lost is told in its place, with what had not become a block yet. */
static void
runs_are_missed(smlm_unit_t *unit)
{
	renew();
	(void)record_for(200);
	settle();
	for (uint32_t i = 0; i < 4; i++)
		hear_anything();
	miss(2);
	SMLM_CHECK_EQ(unit, take(), A_BLOCK);
	SMLM_CHECK(unit, is_next());
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, lost, 6 * HALF - form->frame);
	known.taken += lost;
	while (take() == NONE_YET)
		hear_anything();
	SMLM_CHECK(unit, is_next());
	miss(100);
	SMLM_CHECK(unit, !hardware.runs);
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	SMLM_CHECK_EQ(unit, known.taken + lost, 200 * A_MILLISECOND);
	SMLM_CHECK_EQ(unit, take(), NO_MORE);
}

/* A lent block stays as it is while others are made, and while another recording begins. */
static void
lent_stays(smlm_unit_t *unit)
{
	smlm_lent_t lent, another;

	renew();
	(void)record_for(2000);
	settle();
	while (known.heard < 2 * form->block)
		hear_anything();
	SMLM_CHECK_EQ(unit, open_take(&lent), A_BLOCK);
	memcpy(block, lent.bytes, lent.length);
	SMLM_CHECK_EQ(unit, open_take(&another), NONE_YET);
	for (uint32_t i = 0; i < 2; i++) {
		for (uint32_t run = 0; run < 2 * BLOCKS * form->block / HALF; run++)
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
nothing_is_left(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < 6; i++) {
		const uint32_t way = i / 2;
		/* With a full room, and in the middle of a block. */
		const uint32_t heard = i % 2 == 0 ? (BLOCKS + 2) * form->block :
		    2 * (form->block + form->frame);
		smlm_lent_t lent;

		renew();
		(void)record_for(1000);
		settle();
		while (known.heard < heard)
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
drop_is_told(smlm_unit_t *unit)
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
measures_too(smlm_unit_t *unit)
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
records_at_random(smlm_unit_t *unit)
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

/* The first frame of a block whose second one the hardware lost in part is kept alone. */
static void
test_cut_short(smlm_unit_t *unit)
{
	form = &forms[1];
	renew();
	(void)record_for(1000);
	settle();
	while (known.heard < 5 * FRAME + HALF)
		hear_anything();
	miss(1);
	for (uint32_t i = 0; i < 3; i++) {
		SMLM_CHECK_EQ(unit, take(), A_BLOCK);
		SMLM_CHECK_EQ(unit, block_bytes, i < 2 ? SMLM_SPEECH_GSM_BLOCK_BYTES :
		    SMLM_SPEECH_GSM_FRAME_BYTES);
		SMLM_CHECK(unit, is_next());
	}
	SMLM_CHECK_EQ(unit, take(), A_LOSS);
	form = &forms[0];
}

/* No run but the last is followed by more than two parts of a frame's work. */
static void
test_work_is_shared_out(smlm_unit_t *unit)
{
	uint32_t before = 0, done = 0;

	form = &forms[1];
	renew();
	(void)record_for(1000);
	settle();
	while (known.heard + HALF < known.length) {
		const uint32_t handed = known.heard / FRAME;
		uint32_t is;

		hear_anything();
		is = known.heard / FRAME * SMLM_SPEECH_GSM_PARTS - input.parts;
		SMLM_CHECK(unit, is - before <= 2);
		SMLM_CHECK(unit, known.heard / FRAME == handed || is > before);
		before = is;
		done++;
		if (take() == A_BLOCK)
			SMLM_CHECK(unit, is_next());
	}
	SMLM_CHECK_EQ(unit, done, known.length / HALF - 1);
	form = &forms[0];
}

/* A recording by each codec, of which the same holds. */
static void
by_both(smlm_unit_t *unit, void (*test)(smlm_unit_t *unit))
{
	for (uint32_t i = 0; i < COUNT(forms); i++) {
		form = &forms[i];
		test(unit);
	}
	form = &forms[0];
}

static void
test_lengths(smlm_unit_t *unit)
{
	by_both(unit, lengths_are_kept);
}

static void
test_late(smlm_unit_t *unit)
{
	by_both(unit, late_loses_nothing);
}

static void
test_lost(smlm_unit_t *unit)
{
	by_both(unit, loss_is_told);
}

static void
test_lost_at_the_end(smlm_unit_t *unit)
{
	by_both(unit, loss_at_the_end);
}

static void
test_missed(smlm_unit_t *unit)
{
	by_both(unit, runs_are_missed);
}

static void
test_lent(smlm_unit_t *unit)
{
	by_both(unit, lent_stays);
}

static void
test_forgotten(smlm_unit_t *unit)
{
	by_both(unit, nothing_is_left);
}

static void
test_told_of_a_drop(smlm_unit_t *unit)
{
	by_both(unit, drop_is_told);
}

static void
test_measures_too(smlm_unit_t *unit)
{
	by_both(unit, measures_too);
}

static void
test_record_at_random(smlm_unit_t *unit)
{
	by_both(unit, records_at_random);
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
		SMLM_UNIT_CASE(test_words_and_pauses),
		SMLM_UNIT_CASE(test_quiet_is_as_heard),
		SMLM_UNIT_CASE(test_hiss_is_learned),
		SMLM_UNIT_CASE(test_hiss_stays_known),
		SMLM_UNIT_CASE(test_tone_stays),
		SMLM_UNIT_CASE(test_click_is_forgotten),
		SMLM_UNIT_CASE(test_strong_is_whole),
		SMLM_UNIT_CASE(test_closes_evenly),
		SMLM_UNIT_CASE(test_word_begins),
		SMLM_UNIT_CASE(test_hiss_comes_back),
		SMLM_UNIT_CASE(test_told_of_blocks),
		SMLM_UNIT_CASE(test_cut_short),
		SMLM_UNIT_CASE(test_work_is_shared_out),
		SMLM_UNIT_CASE(test_lengths),
		SMLM_UNIT_CASE(test_late),
		SMLM_UNIT_CASE(test_lost),
		SMLM_UNIT_CASE(test_lost_at_the_end),
		SMLM_UNIT_CASE(test_missed),
		SMLM_UNIT_CASE(test_lent),
		SMLM_UNIT_CASE(test_forgotten),
		SMLM_UNIT_CASE(test_told_of_a_drop),
		SMLM_UNIT_CASE(test_measures_too),
		SMLM_UNIT_CASE(test_record_at_random),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
