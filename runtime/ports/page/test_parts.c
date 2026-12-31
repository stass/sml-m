/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The parts that a page draws, each apart from any program: how bright a light is and
 * how high a buzzer sounds by the wave on its pin, the level of a button, what a
 * converter counts of a potentiometer; and the rule that places the parts, on the
 * programs of spec/page (smlm_page_vectors.h).
 */

#include <math.h>
#include <stdio.h>

#include "hand.h"
#include "light.h"
#include "page.h"
#include "smlm_page_vectors.h"
#include "unit.h"

/* The board asks for a clock, and nothing here runs. */
double
smlm_page_clock(void)
{
	return (0);
}

static void
test_level(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	SMLM_CHECK(unit, smlm_page_light_share(&light, 0) == 0);
	smlm_page_light_set(&light, true, 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 0) == 1);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 100) == 1);
	/* High for 25 of 100, in two parts, and set twice to what it is. */
	smlm_page_light_set(&light, true, 110);
	smlm_page_light_set(&light, false, 120);
	smlm_page_light_set(&light, false, 130);
	smlm_page_light_set(&light, true, 195);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 200) == 0.25);
	/* What was before the span counts no more, but for the level. */
	smlm_page_light_set(&light, false, 250);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 300) == 0.5);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 400) == 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 400) == 0);
}


/* The share of a wave is that of the time in it that is high, however it is asked. */
static void
test_wave(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	/* A quarter of each 1 ms, from 100 us on, over whole periods. */
	smlm_page_light_wave(&light, 1000000, 250000, 100);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 100) == 0);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 10100) == 0.25);
	/* A period in three parts: high, half of the fall, and low. */
	SMLM_CHECK(unit, smlm_page_light_share(&light, 10300) == 1);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 10400) == 0.5);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 11100) == 0);
	/* The same wave again changes nothing. */
	smlm_page_light_wave(&light, 1000000, 250000, 11600);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 12100) == 0.25);
	/* Another waits for the end of the period, and the last of several has it. */
	smlm_page_light_wave(&light, 2000000, 2000000, 12600);
	smlm_page_light_wave(&light, 2000000, 1000000, 12700);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 13100) == 0.25);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 14100) == 1);
	/* A level is there at once. */
	smlm_page_light_wave(&light, 1000000, 500000, 14100);
	smlm_page_light_set(&light, false, 14100);
	SMLM_CHECK(unit, smlm_page_light_share(&light, 20000) == 0);
	/* A wave that is changed more often than it has periods is as bright as it says. */
	for (uint64_t now = 20000; now < 220000; now += 1000)
		smlm_page_light_wave(&light, 20000000,
		    now / 1000 % 2 == 0 ? 2000000 : 2000001, now);
	SMLM_CHECK(unit, fabs(smlm_page_light_share(&light, 220000) - 0.1) < 1e-6);
	smlm_page_light_set(&light, false, 220000);
	/* The latest time that the clock has. */
	smlm_page_light_wave(&light, 1000000, 500000, 220000);
	SMLM_CHECK(unit, smlm_page_light_share(&light, (UINT64_C(1) << 53) - 1) > 0.49);
}

static void
test_pitch(smlm_unit_t *unit)
{
	smlm_page_light_t light = { .began = 0 };

	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 0);
	smlm_page_light_wave(&light, 2000000, 1000000, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 500);
	smlm_page_light_wave(&light, 2000000, 1, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 500);
	smlm_page_light_set(&light, true, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 0);
	smlm_page_light_set(&light, false, 0);
	SMLM_CHECK(unit, smlm_page_light_pitch(&light) == 0);
}

static void
test_level_of_a_button(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, smlm_page_button_level(true, false));
	SMLM_CHECK(unit, !smlm_page_button_level(true, true));
	SMLM_CHECK(unit, !smlm_page_button_level(false, false));
	SMLM_CHECK(unit, smlm_page_button_level(false, true));
}

static void
test_turn(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, smlm_page_turned_count(0), 0);
	SMLM_CHECK_EQ(unit, smlm_page_turned_count(32768), 2048);
	SMLM_CHECK_EQ(unit, smlm_page_turned_count(UINT16_MAX), 4095);
	for (uint32_t turn = 1; turn <= UINT16_MAX; turn++)
		SMLM_CHECK(unit, smlm_page_turned_count(turn) -
		    smlm_page_turned_count(turn - 1) <= 1);
}

static void
test_placing(smlm_unit_t *unit)
{
	for (size_t i = 0; i < sizeof(smlm_page_vectors) /
	    sizeof(smlm_page_vectors[0]); i++) {
		const smlm_page_vector_t *v = &smlm_page_vectors[i];
		const smlm_page_part_t part =
		    smlm_page_part_of(&v->held, v->of_kind, v->libraries);

		if (part != v->part)
			printf("%s:\n", v->name);
		SMLM_CHECK_EQ(unit, part, v->part);
	}
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_level),
		SMLM_UNIT_CASE(test_wave),
		SMLM_UNIT_CASE(test_pitch),
		SMLM_UNIT_CASE(test_level_of_a_button),
		SMLM_UNIT_CASE(test_turn),
		SMLM_UNIT_CASE(test_placing),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
