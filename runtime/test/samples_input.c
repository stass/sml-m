/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a microphone (ports/pins/samples_input.c) over hardware that the test
 * plays: it writes the runs of a script into the input's place and reports each.
 * SMLM_SAMPLES_SOURCE is the driver's source, or one with a fault planted in it.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "unit.h"

#include SMLM_SAMPLES_SOURCE

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

enum { RUN = SMLM_SAMPLES_HEARD_RUN, SETTLING = 3, LEAST = 34, MIDDLE = 7700 };

/* What the operations answer beside a loudness. */
enum { NOTHING = INT32_MIN };

static struct {
	uint32_t	opens, starts, stops, locks, locked;
	uint32_t	next;		/* the run that it writes */
	bool		runs;
	const char	*fault;		/* the first breach, or null */
} hardware;

static smlm_samples_input_t	input;
static smlm_ready_t		ready;

static void
hold(bool holds, const char *what)
{
	if (!holds && hardware.fault == NULL)
		hardware.fault = what;
}

static void
hardware_open(smlm_samples_input_t *of)
{
	hold(of == &input, "another place");
	hardware.opens++;
}

static void
hardware_start(smlm_samples_input_t *of)
{
	hold(of == &input, "another place");
	hold(hardware.locked == 1, "a start outside the lock");
	hold(!hardware.runs, "a start of what runs");
	hardware.runs = true;
	hardware.next = 0;
	hardware.starts++;
}

static void
hardware_stop(smlm_samples_input_t *of)
{
	hold(of == &input, "another place");
	hold(hardware.locked == 1, "a stop outside the lock");
	hold(hardware.runs, "a stop of what rests");
	hardware.runs = false;
	hardware.stops++;
}

static uint32_t
hardware_lock(void)
{
	hardware.locks++;
	return (hardware.locked++);
}

static void
hardware_unlock(uint32_t before)
{
	hardware.locked = before;
}

static const smlm_samples_source_t source = { .settling_runs = SETTLING,
	.least_decibels = LEAST, .open = hardware_open, .start = hardware_start,
	.stop = hardware_stop, .lock = hardware_lock, .unlock = hardware_unlock };

/* Writes the first count levels of a run that goes from strength above the middle to below. */
static void
write_levels(int32_t strength, int32_t middle, uint32_t count)
{
	for (uint32_t i = 0; i < count; i++)
		input.runs[hardware.next][i] = (int16_t)
		    (middle + (i % 2 == 0 ? strength : -strength));
}

static void
hear_around(int32_t strength, int32_t middle)
{
	const uint32_t before = hardware_lock();

	hold(hardware.runs, "a run of what rests");
	write_levels(strength, middle, RUN);
	smlm_samples_heard(&input, input.runs[hardware.next]);
	hardware.next = (hardware.next + 1) % SMLM_SAMPLES_HEARD_RUNS;
	hardware_unlock(before);
}

static void
hear(int32_t strength)
{
	hear_around(strength, MIDDLE);
}

/* An operation takes the lock once, and leaves it as it was. */
static void
hold_locked(uint32_t locks)
{
	hold(hardware.locks == locks + 1 && hardware.locked == 0, "an operation with no lock");
}

static uint32_t
listen(uint32_t what)
{
	return ((uint32_t)smlm_samples_input_calls[LISTEN](&input, what, 0, 0));
}

static int32_t
loudness(void)
{
	const uint32_t locks = hardware.locks;
	const uint64_t answer = smlm_samples_input_calls[LOUDNESS](&input, 0, 0, 0);

	hold_locked(locks);
	if (answer == SMLM_KINDS_ERROR_Samples_input_loudness_Empty)
		return (NOTHING);
	hold((uint32_t)answer == 0, "another status");
	return ((int32_t)(answer >> 32));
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
	smlm_samples_input_configure((void *)(uintptr_t)&source, &ready, &input, &(int64_t){ PLAIN }, NULL,
	    SMLM_KINDS_END_Samples_input_drop);
}

static void
settle(void)
{
	for (uint32_t i = 0; i < SETTLING; i++)
		hear(0);
}

static void
renew_listening(void)
{
	renew();
	(void)listen(MEASURE);
	settle();
}

/* The decibels of a run that goes that far to each side, whose mean square is the square. */
static int32_t
decibels_of(int32_t strength)
{
	return (LEAST + (int32_t)lround(20 * log10(strength)));
}

/* -------------------------------------------------------------- the cases */

static void
test_rests_until_asked(smlm_unit_t *unit)
{
	renew();
	SMLM_CHECK_EQ(unit, hardware.opens, 1);
	SMLM_CHECK_EQ(unit, loudness(), NOTHING);
	SMLM_CHECK_EQ(unit, listen(REST), 0);
	SMLM_CHECK_EQ(unit, hardware.starts, 0);
	SMLM_CHECK_EQ(unit, listen(MEASURE), 0);
	SMLM_CHECK_EQ(unit, listen(MEASURE), 0);
	SMLM_CHECK_EQ(unit, hardware.starts, 1);
	SMLM_CHECK_EQ(unit, listen(DOINGS), SMLM_KINDS_ERROR_Samples_input_listen_Range);
	SMLM_CHECK_EQ(unit, listen(UINT32_MAX), SMLM_KINDS_ERROR_Samples_input_listen_Range);
	SMLM_CHECK(unit, hardware.runs);
	SMLM_CHECK(unit, hardware.fault == NULL);
}

/* The loudest since the last answer, wherever it stood among the runs. */
static void
test_loudest(smlm_unit_t *unit)
{
	static const int32_t rows[][3] = { { 1000, 100, 10 }, { 100, 1000, 10 },
		{ 10, 100, 1000 } };

	renew_listening();
	for (uint32_t i = 0; i < COUNT(rows); i++) {
		for (uint32_t k = 0; k < 3; k++)
			hear(rows[i][k]);
		SMLM_CHECK_EQ(unit, loudness(), decibels_of(1000));
		SMLM_CHECK_EQ(unit, loudness(), NOTHING);
		hear(50);
		SMLM_CHECK_EQ(unit, loudness(), decibels_of(50));
	}
	SMLM_CHECK(unit, hardware.fault == NULL);
}

/*
 * Decibels, to the nearest or its neighbor: of every strength of a converter of 14 bits
 * and the strongest that there is, around any middle.  Twice as strong is 6.02 more,
 * which the two whole figures show as 6 or 7.
 */
static void
test_decibels(smlm_unit_t *unit)
{
	renew_listening();
	for (int32_t strength = 1; strength < 1 << 13; strength++) {
		int32_t found, more;

		hear_around(strength, strength % 3 * 4000);
		found = loudness();
		SMLM_CHECK(unit, found == decibels_of(strength) ||
		    found == decibels_of(strength) - 1);
		hear(2 * strength);
		more = loudness() - found;
		SMLM_CHECK(unit, more == 6 || more == 7);
	}
	hear_around(INT16_MAX, 0);
	SMLM_CHECK_EQ(unit, loudness(), decibels_of(INT16_MAX));
	hear_around(0, INT16_MIN);
	SMLM_CHECK_EQ(unit, loudness(), LEAST);
	hear_around(0, INT16_MAX);
	SMLM_CHECK_EQ(unit, loudness(), LEAST);
}

/* A tone is as loud as its own mean square says, wherever in it a run begins. */
static void
test_tone(smlm_unit_t *unit)
{
	const double pi = acos(-1);

	renew_listening();
	for (uint32_t begins = 0; begins < RUN; begins++) {
		for (uint32_t i = 0; i < RUN; i++)
			input.runs[0][i] = (int16_t)(MIDDLE + lround(1414.2 *
			    sin(2 * pi * 440 * (begins + i) /
				SMLM_SAMPLES_HEARD_A_SECOND)));
		hardware_lock();
		smlm_samples_heard(&input, input.runs[0]);
		hardware_unlock(0);
		SMLM_CHECK(unit, abs(loudness() - decibels_of(1000)) <= 1);
	}
}

static void
test_settling(smlm_unit_t *unit)
{
	renew();
	for (uint32_t round = 0; round < 2; round++) {
		(void)listen(MEASURE);
		for (uint32_t i = 0; i < SETTLING; i++) {
			hear(8000);
			SMLM_CHECK_EQ(unit, loudness(), NOTHING);
			SMLM_CHECK(unit, !was_told());
		}
		hear(20);
		SMLM_CHECK(unit, was_told());
		SMLM_CHECK_EQ(unit, loudness(), decibels_of(20));
		(void)listen(REST);
	}
	SMLM_CHECK(unit, hardware.fault == NULL);
}

/* A signal for a holder that was answered Empty, once, and for no other. */
static void
test_told(smlm_unit_t *unit)
{
	renew_listening();
	hear(10);
	SMLM_CHECK(unit, !was_told());
	(void)loudness();
	hear(10);
	SMLM_CHECK(unit, !was_told());
	(void)loudness();
	(void)loudness();
	hear(10);
	SMLM_CHECK(unit, was_told());
	hear(10);
	SMLM_CHECK(unit, !was_told());
}

static void
test_rest(smlm_unit_t *unit)
{
	renew_listening();
	hear(1000);
	SMLM_CHECK_EQ(unit, listen(REST), 0);
	SMLM_CHECK_EQ(unit, listen(REST), 0);
	SMLM_CHECK_EQ(unit, hardware.stops, 1);
	SMLM_CHECK_EQ(unit, loudness(), NOTHING);
	(void)listen(MEASURE);
	settle();
	hear(10);
	SMLM_CHECK_EQ(unit, loudness(), decibels_of(10));
	SMLM_CHECK(unit, hardware.fault == NULL);
}

/* An end, in the middle of a run: the input rests and the next holder hears its own. */
static void
test_end(smlm_unit_t *unit)
{
	renew_listening();
	hear(1000);
	write_levels(8000, MIDDLE, RUN / 2);
	smlm_samples_input_reset(&input, SMLM_KINDS_END_Samples_input_drop);
	smlm_samples_input_reset(&input, SMLM_KINDS_END_Samples_input_drop);
	SMLM_CHECK_EQ(unit, hardware.stops, 1);
	SMLM_CHECK_EQ(unit, loudness(), NOTHING);
	(void)listen(MEASURE);
	SMLM_CHECK_EQ(unit, loudness(), NOTHING);
	settle();
	SMLM_CHECK_EQ(unit, loudness(), NOTHING);
	hear(10);
	SMLM_CHECK_EQ(unit, loudness(), decibels_of(10));
	SMLM_CHECK_EQ(unit, hardware.starts, 2);
	SMLM_CHECK(unit, hardware.fault == NULL);
	/* The one that was answered Empty is gone, and the next one is told of nothing. */
	renew_listening();
	(void)loudness();
	smlm_samples_input_reset(&input, SMLM_KINDS_END_Samples_input_drop);
	(void)listen(MEASURE);
	settle();
	hear(10);
	SMLM_CHECK(unit, !was_told());
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_rests_until_asked),
		SMLM_UNIT_CASE(test_loudest),
		SMLM_UNIT_CASE(test_decibels),
		SMLM_UNIT_CASE(test_tone),
		SMLM_UNIT_CASE(test_settling),
		SMLM_UNIT_CASE(test_told),
		SMLM_UNIT_CASE(test_rest),
		SMLM_UNIT_CASE(test_end),
	};

	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
