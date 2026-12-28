/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The times out of samples (pulse_samples.h): what the samples of a level that is known
 * at each place give, against a count of them one by one.
 */

#include <stdint.h>
#include <string.h>

#include "pulse_samples.h"
#include "unit.h"

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum { WORDS = 24, SAMPLES = WORDS * 32, TIMES = 84, ROUNDS = 20000 };

static uint32_t samples[WORDS];
static uint16_t times[TIMES + 1];

static bool
sample(uint32_t which)
{
	return ((((const uint8_t *)samples)[which / 8] >> (7 - which % 8) & 1) != 0);
}

static void
set_sample(uint32_t which, bool high)
{
	uint8_t *const byte = &((uint8_t *)samples)[which / 8];
	const uint8_t bit = (uint8_t)(0x80 >> which % 8);

	*byte = high ? *byte | bit : *byte & (uint8_t)~bit;
}

/* The same as is tested, a sample at a time. */
static uint32_t
count_times(uint32_t from, uint32_t end, uint32_t period, uint16_t *counted,
    uint32_t most)
{
	uint32_t found = 0, began = from;
	bool high = false;

	for (uint32_t i = from; i < end && found < most; i++)
		if (sample(i) != high) {
			counted[found++] = (uint16_t)((i - began) * period);
			began = i;
			high = !high;
		}
	return (found);
}

static uint32_t
next_random(void)
{
	static uint32_t state = 1;

	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return (state);
}

/* Stretches from one sample to several words, at every place of a word. */
static void
test_times(smlm_unit_t *unit)
{
	for (uint32_t round = 0; round < ROUNDS; round++) {
		static const uint32_t rare[] = { 2, 9, 40, 200 };
		const uint32_t end = next_random() % (SAMPLES + 1);
		const uint32_t from = next_random() % (end + 1);
		const uint32_t most = next_random() % (TIMES + 1);
		const uint32_t period = 1 + next_random() % 4;
		uint16_t counted[TIMES];
		bool high = next_random() % 2 == 0;
		uint32_t due;

		for (uint32_t i = 0; i < SAMPLES; i++) {
			if (next_random() % rare[round % COUNT(rare)] == 0)
				high = !high;
			set_sample(i, high);
		}
		due = count_times(from, end, period, counted, most);
		times[most] = 0xa5a5;
		SMLM_CHECK_EQ(unit, smlm_pulse_samples_times(samples, from, end, period,
		    times, most), due);
		SMLM_CHECK(unit, memcmp(times, counted, due * sizeof(times[0])) == 0);
		SMLM_CHECK_EQ(unit, times[most], 0xa5a5);
	}
}

/* A pad that is high at first, one that stays low, and one that stays high. */
static void
test_first_time(smlm_unit_t *unit)
{
	memset(samples, 0, sizeof(samples));
	SMLM_CHECK_EQ(unit, smlm_pulse_samples_times(samples, 0, SAMPLES, 2, times,
	    TIMES), 0);
	memset(samples, 0xff, sizeof(samples));
	SMLM_CHECK_EQ(unit, smlm_pulse_samples_times(samples, 0, SAMPLES, 2, times,
	    TIMES), 1);
	SMLM_CHECK_EQ(unit, times[0], 0);
}

/*
 * A pulse of 40 samples whose edge falls on either side of the sample that is known for it,
 * at every place of a word, and a line that stands still there, high and low.
 */
static void
test_edge(smlm_unit_t *unit)
{
	for (uint32_t known = 0; known < 70; known++)
		for (uint32_t late = 0; late < 2; late++) {
			uint32_t first;

			for (uint32_t i = 0; i < SAMPLES; i++)
				set_sample(i, i < known + late || i >= known + late + 40);
			first = smlm_pulse_samples_first(samples, known);
			SMLM_CHECK_EQ(unit, first, known + late);
			SMLM_CHECK_EQ(unit, smlm_pulse_samples_times(samples, first,
			    SAMPLES, 2, times, TIMES), 1);
			SMLM_CHECK_EQ(unit, times[0], 80);
			memset(samples, late != 0 ? 0xff : 0, sizeof(samples));
			SMLM_CHECK_EQ(unit, smlm_pulse_samples_first(samples, known),
			    known);
		}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_times),
	SMLM_UNIT_CASE(test_first_time),
	SMLM_UNIT_CASE(test_edge),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
