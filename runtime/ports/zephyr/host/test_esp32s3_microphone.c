/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The glue of the T-Deck's microphones over the model of the chip and the converter
 * (esp32s3_microphone_model.h), with this test in the place of the port above it: what it
 * heard, in which order, and what it was told of.  Each level that is sent is the count of the
 * ones before it, so a run that is half another one's shows.
 */

#include <stdio.h>
#include <string.h>

#include "board.h"
#include "esp32s3_microphone_model.h"
#include "fake_esp32s3_microphone.h"
#include "smlm_zephyr.h"
#include "unit.h"

enum { RUN = 128, RATE = 16000, NEVER = -1 };

static alignas(uint32_t) int16_t runs[2][RUN];
static struct {
	uint32_t	sent;		/* frames since the start */
	uint32_t	heard;		/* runs */
	uint32_t	missed;
	uint32_t	torn;		/* runs whose levels do not follow each other */
	uint32_t	behind;		/* the level that the next run begins with at the least */
	int		stop_in;	/* the report in which the holder stops */
	uint32_t	reads_for;	/* frames that pass while a run is read */
	bool		is_away;	/* the two runs are another's */
} user;

/* A run is whole when its levels follow each other, at the end of its reading too. */
void
smlm_zephyr_microphone_full(uint32_t run)
{
	const int16_t *const levels = runs[run];

	if (user.is_away || (uint16_t)levels[0] < user.behind)
		user.torn++;
	for (uint32_t i = 0; i < user.reads_for; i++)
		microphone_model_hear((int16_t)user.sent++);
	for (uint32_t i = 0; i < RUN; i++)
		if (levels[i] != (int16_t)(levels[0] + (int)i))
			user.torn++;
	user.behind = (uint16_t)levels[0] + RUN;
	if ((int)user.heard++ == user.stop_in)
		smlm_zephyr_microphone_stop();
}

void
smlm_zephyr_microphone_missed(void)
{
	user.missed++;
}

/* Nothing was asked of the chip or of the converter that their makers do not allow. */
static void
check_use(smlm_unit_t *unit)
{
	if (microphone_model_fault() != NULL)
		fprintf(stderr, "the model: %s\n", microphone_model_fault());
	SMLM_CHECK(unit, microphone_model_fault() == NULL);
}

static void
open_anew(bool looks_ahead)
{
	microphone_model_begin(looks_ahead);
	(void)fake_microphone_init();
	memset(&user, 0, sizeof(user));
	user.stop_in = NEVER;
	smlm_zephyr_microphone_open();
}

static void
start(void)
{
	const uint32_t before = smlm_zephyr_microphone_lock();

	smlm_zephyr_microphone_start(runs[0], runs[1], RUN, RATE);
	smlm_zephyr_microphone_unlock(before);
}

static void
stop(void)
{
	const uint32_t before = smlm_zephyr_microphone_lock();

	smlm_zephyr_microphone_stop();
	smlm_zephyr_microphone_unlock(before);
}

/*
 * So many frames, those that pass in a report among them, with a handler that comes so many
 * frames behind its asking.
 */
static void
pass(uint32_t frames, uint32_t late)
{
	const uint32_t end = user.sent + frames;
	uint32_t asked = 0;

	while (user.sent < end) {
		microphone_model_hear((int16_t)user.sent++);
		if (microphone_model_asks() && asked++ >= late) {
			microphone_model_interrupt();
			asked = 0;
		}
	}
}

#define	FOR_EACH_CHIP(ahead)	for (int ahead = 0; ahead < 2; ahead++)

static void
test_sound(smlm_unit_t *unit)
{
	FOR_EACH_CHIP(ahead) {
		open_anew(ahead != 0);
		SMLM_CHECK(unit, microphone_model_is_still());
		start();
		SMLM_CHECK(unit, microphone_model_has_clocks());
		pass(RATE, 0);
		SMLM_CHECK_EQ(unit, user.heard, RATE / RUN);
		SMLM_CHECK_EQ(unit, user.torn, 0);
		SMLM_CHECK_EQ(unit, user.missed, 0);
		SMLM_CHECK_EQ(unit, user.behind, RATE);
		stop();
		SMLM_CHECK(unit, microphone_model_is_still());
		check_use(unit);
	}
}

/*
 * A handler that is late by less than a run but its tail costs nothing.  One that is later
 * finds the DMA halted: what was full is whole, and a loss is told.
 */
static void
test_late(smlm_unit_t *unit)
{
	enum { TAIL = 8 };

	FOR_EACH_CHIP(ahead)
		for (uint32_t late = 0; late < 3 * RUN; late++) {
			const bool is_in_time = late < RUN - TAIL - 1;

			open_anew(ahead != 0);
			start();
			pass(20 * RUN, late);
			pass(2 * RUN, 0);
			SMLM_CHECK_EQ(unit, user.torn, 0);
			SMLM_CHECK(unit, user.heard > 0);
			if (is_in_time)
				SMLM_CHECK_EQ(unit, user.missed, 0);
			if (late >= RUN)
				SMLM_CHECK(unit, user.missed > 0);
			SMLM_CHECK(unit, !microphone_model_has_halted());
			check_use(unit);
		}
}

/* A run that is read for longer than the next one takes is not written meanwhile. */
static void
test_slow(smlm_unit_t *unit)
{
	FOR_EACH_CHIP(ahead)
		for (uint32_t reads_for = 0; reads_for < 3 * RUN; reads_for += 7) {
			open_anew(ahead != 0);
			user.reads_for = reads_for;
			start();
			pass(20 * RUN, 0);
			SMLM_CHECK_EQ(unit, user.torn, 0);
			if (reads_for > RUN)
				SMLM_CHECK(unit, user.missed > 0);
			check_use(unit);
		}
}

/* No handler any more: the DMA fills the two runs and writes nothing else. */
static void
test_hang(smlm_unit_t *unit)
{
	int16_t as_filled[2][RUN];

	open_anew(true);
	start();
	for (uint32_t i = 0; i < 2 * RUN; i++)
		microphone_model_hear((int16_t)user.sent++);
	SMLM_CHECK(unit, microphone_model_has_halted());
	memcpy(as_filled, runs, sizeof(runs));
	for (uint32_t i = 0; i < 5 * RUN; i++)
		microphone_model_hear(-1);
	SMLM_CHECK(unit, memcmp(as_filled, runs, sizeof(runs)) == 0);
}

/* A stop at any moment, in a report too, and the runs are another's from then on. */
static void
test_stop(smlm_unit_t *unit)
{
	static const int16_t others[2][RUN];

	for (uint32_t frames = 0; frames < 3 * RUN; frames++) {
		open_anew(true);
		start();
		pass(frames, RUN / 2);
		stop();
		SMLM_CHECK(unit, microphone_model_is_still());
		memset(runs, 0, sizeof(runs));
		user.is_away = true;
		for (uint32_t i = 0; i < 3 * RUN; i++)
			microphone_model_hear(1);
		SMLM_CHECK(unit, memcmp(runs, others, sizeof(runs)) == 0);
		SMLM_CHECK(unit, !microphone_model_asks());
		user.is_away = false;
		user.sent = user.heard = user.behind = 0;
		start();
		pass(4 * RUN, 0);
		SMLM_CHECK_EQ(unit, user.heard, 4);
		SMLM_CHECK_EQ(unit, user.torn, 0);
		check_use(unit);
	}
	open_anew(true);
	user.stop_in = 2;
	start();
	pass(10 * RUN, 0);
	SMLM_CHECK_EQ(unit, user.heard, 3);
	SMLM_CHECK(unit, microphone_model_is_still());
	check_use(unit);
}

/* Where a host left the end of an engine out, an open ends what the last one began. */
static void
test_open_over(smlm_unit_t *unit)
{
	open_anew(true);
	start();
	pass(RUN + 5, 0);
	smlm_zephyr_microphone_open();
	SMLM_CHECK(unit, microphone_model_is_still());
	user.is_away = true;
	pass(3 * RUN, 0);
	SMLM_CHECK_EQ(unit, user.heard, 1);
	check_use(unit);
}

/* What the data sheet says of each register, for the one input that is heard. */
static void
test_converter(smlm_unit_t *unit)
{
	static const struct {
		uint8_t	address, value;
	} first_input[] = { { 0x00, 0x41 }, { 0x01, 0x34 }, { 0x02, 0xc1 }, { 0x11, 0x60 },
		{ 0x12, 0x02 }, { 0x40, 0x43 }, { 0x41, 0x70 }, { 0x43, 0x1a }, { 0x4b, 0x00 },
		{ 0x4c, 0xff } };

	static_assert(SMLM_ZEPHYR_MICROPHONE_PLACE == 0, "the first input is heard");
	open_anew(true);
	for (uint32_t i = 0; i < sizeof(first_input) / sizeof(first_input[0]); i++)
		SMLM_CHECK_EQ(unit, microphone_model_register(first_input[i].address),
		    first_input[i].value);
	SMLM_CHECK(unit, microphone_model_lines_are_the_bus());
	SMLM_CHECK_EQ(unit, microphone_model_writes(), 22);
	smlm_tdeck_converter_off();
	SMLM_CHECK_EQ(unit, microphone_model_register(0x00), 0x32);
	SMLM_CHECK_EQ(unit, microphone_model_writes(), 24);
	check_use(unit);
}

/* A converter that does not answer is left alone, and one that holds the data is clocked free. */
static void
test_line(smlm_unit_t *unit)
{
	microphone_model_begin(true);
	(void)fake_microphone_init();
	microphone_model_silence(true);
	smlm_zephyr_microphone_open();
	SMLM_CHECK_EQ(unit, microphone_model_writes(), 0);
	SMLM_CHECK(unit, microphone_model_lines_are_the_bus());
	for (uint32_t clocks = 0; clocks <= 9; clocks++) {
		microphone_model_begin(true);
		(void)fake_microphone_init();
		microphone_model_hold(clocks);
		smlm_zephyr_microphone_open();
		SMLM_CHECK_EQ(unit, microphone_model_writes(), 22);
		check_use(unit);
	}
}

int
main(int argc, char **argv)
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_sound), SMLM_UNIT_CASE(test_late), SMLM_UNIT_CASE(test_slow),
		SMLM_UNIT_CASE(test_hang),
		SMLM_UNIT_CASE(test_stop), SMLM_UNIT_CASE(test_open_over),
		SMLM_UNIT_CASE(test_converter), SMLM_UNIT_CASE(test_line) };

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
