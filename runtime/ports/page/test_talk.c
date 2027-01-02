/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The two voices that a drawn board meets, apart from any program: the made-up one that its
 * microphone hears, by its pitch and by where its sounds are loud, and the other board that
 * is a parrot.
 */

#include <math.h>
#include <string.h>

#include "greeting.h"
#include "page.h"
#include "parrot.h"
#include "unit.h"

enum {
	A_MS = (int)SMLM_PAGE_GREETING_A_SECOND / 1000,
	ROUND = 1900 * A_MS,
	PAUSE = 300,
	NUMBER = 40
};

double
smlm_page_clock(void)
{
	return (0);
}

static double	round_of_it[2 * ROUND];

static void
say_two_rounds(void)
{
	smlm_page_greeting_t voice = { .sample = 0 };

	for (uint32_t i = 0; i < 2 * ROUND; i++)
		round_of_it[i] = smlm_page_greeting_next(&voice);
}

static double
loudness(uint32_t from_ms, uint32_t to_ms)
{
	double squares = 0;

	for (uint32_t i = from_ms * A_MS; i < to_ms * A_MS; i++)
		squares += round_of_it[i] * round_of_it[i];
	return (sqrt(squares / ((to_ms - from_ms) * A_MS)));
}

/* How much of a tone is in a part of it, and of those around it. */
static double
around(double hertz, uint32_t from_ms, uint32_t to_ms)
{
	const double turn = 2 * 3.14159265358979323846 / SMLM_PAGE_GREETING_A_SECOND;
	double sum = 0;

	for (double tone = hertz - 120; tone <= hertz + 120; tone += 10) {
		double along = 0, across = 0;

		for (uint32_t i = from_ms * A_MS; i < to_ms * A_MS; i++) {
			along += round_of_it[i] * cos(turn * tone * i);
			across += round_of_it[i] * sin(turn * tone * i);
		}
		sum += along * along + across * across;
	}
	return (sum);
}

/* The pitch of a part: the period, of those of a voice, at which it is most like itself. */
static double
pitch(uint32_t from_ms, uint32_t to_ms)
{
	double most = 0;
	uint32_t best = 1;

	for (uint32_t period = SMLM_PAGE_GREETING_A_SECOND / 250;
	    period < SMLM_PAGE_GREETING_A_SECOND / 70; period++) {
		double alike = 0;

		for (uint32_t i = from_ms * A_MS; i < to_ms * A_MS; i++)
			alike += round_of_it[i] * round_of_it[i + period];
		if (alike > most) {
			most = alike;
			best = period;
		}
	}
	return ((double)SMLM_PAGE_GREETING_A_SECOND / best);
}

static void
test_greeting(smlm_unit_t *unit)
{
	static double first[ROUND];

	say_two_rounds();
	memcpy(first, round_of_it, sizeof(first));
	say_two_rounds();
	SMLM_CHECK(unit, memcmp(first, round_of_it, sizeof(first)) == 0);
	SMLM_CHECK(unit, loudness(0, 30) < 100);
	SMLM_CHECK(unit, loudness(120, 180) > 1000);
	SMLM_CHECK(unit, loudness(360, 440) > 2000);
	SMLM_CHECK(unit, loudness(700, 840) < 1);
	SMLM_CHECK(unit, loudness(960, 1020) > 1000);
	SMLM_CHECK(unit, loudness(1900 + 120, 1900 + 180) > 1000);
}

/* A question goes up and an answer down. */
static void
test_pitch(smlm_unit_t *unit)
{
	say_two_rounds();
	SMLM_CHECK(unit, fabs(pitch(130, 180) - 123) < 6);
	SMLM_CHECK(unit, fabs(pitch(430, 480) - 149) < 6);
	SMLM_CHECK(unit, fabs(pitch(840 + 130, 840 + 180) - 128) < 6);
	SMLM_CHECK(unit, fabs(pitch(840 + 430, 840 + 480) - 104) < 6);
}

/* The "e" has its second resonance at 1700, where the "o" has none, and the "o" at 880. */
static void
test_resonances(smlm_unit_t *unit)
{
	say_two_rounds();
	SMLM_CHECK(unit, around(1700, 120, 190) > 4 * around(1100, 120, 190));
	SMLM_CHECK(unit, around(880, 350, 450) > 20 * around(1700, 350, 450));
}

static smlm_message_t
block_of(uint32_t number, uint8_t part)
{
	smlm_message_t block = { .header = { .number = number, .content_bytes = 1,
	    .part = part, .parts = 3, .form = SMLM_BLUETOOTH_MESSAGE_FORM_VOICE } };

	block.content[0] = (uint8_t)(number + part);
	return (block);
}

static smlm_page_parrot_t parrot;

/* A voice of three blocks that is said twice, from the moment on. */
static void
speak(uint32_t number, uint64_t moment)
{
	smlm_message_t block;

	for (uint8_t i = 0; i < 6; i++) {
		block = block_of(number, i % 3);
		smlm_page_parrot_hears(&parrot, &block,
		    moment + i * SMLM_BLUETOOTH_VOICE_PACE_MS);
	}
}

static void
test_parrot(smlm_unit_t *unit)
{
	smlm_message_t said;
	uint64_t due;

	smlm_page_parrot_begin(&parrot, PAUSE, NUMBER);
	SMLM_CHECK(unit, smlm_page_parrot_due(&parrot) == UINT64_MAX);
	speak(7, 1000);
	due = 1000 + 5 * SMLM_BLUETOOTH_VOICE_PACE_MS + PAUSE + SMLM_BLUETOOTH_VOICE_PACE_MS;
	for (uint8_t i = 0; i < 6; i++) {
		SMLM_CHECK_EQ(unit, (int64_t)smlm_page_parrot_due(&parrot), (int64_t)due);
		SMLM_CHECK(unit, !smlm_page_parrot_says(&parrot, due - 1, &said));
		SMLM_CHECK(unit, smlm_page_parrot_says(&parrot, due, &said));
		SMLM_CHECK_EQ(unit, said.header.number, NUMBER + 1);
		SMLM_CHECK_EQ(unit, said.header.part, i % 3);
		SMLM_CHECK_EQ(unit, said.content[0], 7 + i % 3);
		due += SMLM_BLUETOOTH_VOICE_PACE_MS;
	}
	SMLM_CHECK(unit, smlm_page_parrot_due(&parrot) == UINT64_MAX);
	SMLM_CHECK(unit, !smlm_page_parrot_says(&parrot, UINT64_MAX / 2, &said));
}

/* Who is spoken to falls silent, and says the last that it heard. */
static void
test_interrupted(smlm_unit_t *unit)
{
	smlm_message_t said;
	uint32_t count = 0;

	smlm_page_parrot_begin(&parrot, PAUSE, NUMBER);
	speak(7, 1000);
	SMLM_CHECK(unit, smlm_page_parrot_says(&parrot, 1400, &said));
	speak(8, 1400);
	while (smlm_page_parrot_says(&parrot, 3000, &said)) {
		SMLM_CHECK_EQ(unit, said.header.number, NUMBER + 2);
		SMLM_CHECK_EQ(unit, said.content[0], 8 + said.header.part);
		count++;
	}
	SMLM_CHECK_EQ(unit, count, 6);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_greeting),
		SMLM_UNIT_CASE(test_pitch),
		SMLM_UNIT_CASE(test_resonances),
		SMLM_UNIT_CASE(test_parrot),
		SMLM_UNIT_CASE(test_interrupted),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
