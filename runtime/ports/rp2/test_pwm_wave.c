/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The counts of a PWM wave (pwm_wave.h) on the host, for the chip whose header the
 * build gives.  Some waves are written down, computed apart.  Over each period about
 * the longest of each divider and many between, up to the greatest 32-bit number, and
 * the high times about both ends of each, the wave is judged in 64 bits by what it
 * promises, the nearest that the least divider makes.  And where a cycle is a whole
 * number of nanoseconds, the RP2040's, every wave is the one that whole nanoseconds give.
 */

#include <stdio.h>

#include "pwm_wave.h"

enum { MOST_COUNTS = 65535, MOST_DIVIDER = 255 };

/* A wave, or none where the counts are 0. */
typedef struct known {
	uint32_t	period, high;
	uint32_t	counts, level, divider;
} known_t;

#define	MHZ	(SMLM_CHIP_CLOCK_HZ / 1000000)
#if defined(SMLM_TEST_RP2040)
static_assert(MHZ == 125);
static const uint32_t greatest = 133691400;
static const known_t known[] = {
	{ 1000, 500, 125, 63, 1 },
	{ 20000000, 1500000, 64103, 4808, 39 },
	{ 133691400, 66845700, 65535, 32768, 255 },
	{ 500000, 5, 62500, 1, 1 },
	/* The longest of the first divider, and the next nanosecond. */
	{ 524280, 262140, 65535, 32768, 1 },
	{ 524281, 262140, 32768, 16384, 2 },
};
#elif defined(SMLM_TEST_RP2350)
static_assert(MHZ == 150);
static const uint32_t greatest = 111409500;
static const known_t known[] = {
	{ 1000, 500, 150, 75, 1 },
	{ 20000000, 1500000, 65217, 4891, 46 },
	{ 111409500, 55704750, 65535, 32768, 255 },
	{ 500000, 5, 0, 0, 0 },
	{ 436900, 218450, 65535, 32768, 1 },
	{ 436901, 218450, 32768, 16384, 2 },
};
#else
#error "the chip under test"
#endif

static unsigned wrong;

static void
must(bool holds, const char *what, uint32_t period, uint32_t high)
{
	if (!holds && wrong++ < 10)
		printf("%s: %u high of %u\n", what, high, period);
}

static uint64_t
distance(uint64_t a, uint64_t b)
{
	return (a > b ? a - b : b - a);
}

/* ---- the waves computed apart ---- */

static void
waves_written_down(void)
{
	smlm_rp2_wave_t wave;

	for (unsigned i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
		const known_t *const k = &known[i];
		const bool made = smlm_rp2_wave_of(k->period, k->high, &wave);

		must(made == (k->counts != 0) && (!made ||
		    (wave.counts == k->counts && wave.level == k->level &&
		    wave.divider == k->divider)), "another wave", k->period,
		    k->high);
	}
	must(!smlm_rp2_wave_of(greatest + 1, 0, &wave), "too long", greatest + 1,
	    0);
	must(!smlm_rp2_wave_of(999, 0, &wave), "too short", 999, 0);
}

/* ---- what a wave promises ---- */

/* Times in thousandths of a cycle, of which a nanosecond has MHZ and a cycle 1,000. */
static bool
right(uint32_t period, uint32_t high)
{
	const uint64_t longest = UINT64_C(1000) * MOST_COUNTS;
	const uint64_t asked = (uint64_t)period * MHZ;
	const uint64_t asked_high = (uint64_t)high * MHZ;
	smlm_rp2_wave_t wave = { .divider = 0 };
	const bool made = smlm_rp2_wave_of(period, high, &wave);
	uint64_t count, level;

	if (period < 1000 || period > greatest)
		return (!made && wave.divider == 0);
	if (!made) {
		/* The nearest count to the high time is an end it is not at. */
		count = (asked + longest - 1) / longest * 1000;
		level = (2 * asked_high + count) / (2 * count);
		return (high != 0 && high != period && (level == 0 ||
		    level == (2 * asked + count) / (2 * count)));
	}
	count = wave.divider * UINT64_C(1000);
	return (wave.divider != 0 &&
	    2 * distance(wave.counts * count, asked) <= count &&
	    2 * distance(wave.level * count, asked_high) <= count &&
	    (wave.divider == 1 || (count - 1000) * MOST_COUNTS < asked) &&
	    (wave.level == 0) == (high == 0) &&
	    (wave.level == wave.counts) == (high == period));
}

static void
about(uint32_t period)
{
	const uint32_t highs[] = { 0, 1, 3, 4, 5, 8, 1019, 1020, 1021, 2040,
	    period / 3, period / 2, period - 2041, period - 1021, period - 1020,
	    period - 8, period - 5, period - 4, period - 3, period - 1, period };

	for (unsigned i = 0; i < sizeof(highs) / sizeof(highs[0]); i++)
		if (highs[i] <= period)
			must(right(period, highs[i]), "wrong", period, highs[i]);
}

static void
promises(void)
{
	for (uint64_t divider = 0; divider <= MOST_DIVIDER + 1; divider++)
		for (uint32_t near = 0; near < 9; near++)
			about((uint32_t)(divider * MOST_COUNTS * 1000 / MHZ) +
			    near - 4);
	for (uint32_t period = 0; period < 3000; period++)
		about(period);
	for (uint64_t period = 3000; period <= UINT32_MAX; period += 10007)
		about((uint32_t)period);
	about(INT32_MAX);
	about(UINT32_MAX);
}

/* ---- a cycle of whole nanoseconds ---- */

#ifdef SMLM_TEST_RP2040
enum { CYCLE_NS = 1000 / MHZ };
static_assert(CYCLE_NS * MHZ == 1000);

/* The wave is that of whole nanoseconds, or neither is one. */
static void
same(uint32_t period, uint32_t high)
{
	const uint32_t longest = CYCLE_NS * MOST_COUNTS;
	const uint32_t divider = (period + longest - 1) / longest;
	const uint32_t count = divider * CYCLE_NS;
	const uint32_t counts = (period + count / 2) / count;
	const uint32_t level = (high + count / 2) / count;
	const bool due = (level != 0 || high == 0) &&
	    (level != counts || high == period);
	smlm_rp2_wave_t wave;
	const bool made = smlm_rp2_wave_of(period, high, &wave);

	must(made == due && (!made || (wave.divider == divider &&
	    wave.counts == counts && wave.level == level)),
	    "not the wave of whole nanoseconds", period, high);
}

/*
 * Every period that the chip makes and, under each divider, every high time.  The
 * divider of each arithmetic never falls as the period grows, and under one divider
 * neither do the counts of a period or of a high time, since no product passes 32 bits.
 * So two that agree on each side of every step of one agree between the steps too.
 */
static void
every_wave(void)
{
	for (uint32_t divider = 1; divider <= MOST_DIVIDER; divider++) {
		const uint32_t count = divider * CYCLE_NS;
		const uint32_t last = count * MOST_COUNTS;
		const uint32_t first = divider == 1 ? 1000 :
		    (count - CYCLE_NS) * MOST_COUNTS + 1;

		same(first, 0);
		same(last, last);
		for (uint32_t step = count / 2; step <= last; step += count) {
			if (step > first) {
				same(step - 1, 0);
				same(step, 0);
			}
			same(last, step - 1);
			same(last, step);
		}
	}
}
#else
static void
every_wave(void)
{
}
#endif

int
main(void)
{
	waves_written_down();
	promises();
	every_wave();
	return (wrong != 0);
}
