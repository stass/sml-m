/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The board's own test of timed pulses (test_pulse_board.c) on a host, over a model of
 * two pads and of the blocks that move and watch them: what it says of a sampler that
 * keeps the kind's figures is said of one here, before anybody runs it on a board.  Time
 * goes on as the test looks at it.  One run of the test, and its verdict is the
 * program's.  The model has every block do what the test hopes for, so it settles
 * nothing about a chip.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smlm_zephyr.h"
#include "test_pulse_pad.h"

enum {
	PADS = 2,
	QUANTUM = 4,			/* steps between two looks at the pads */
	STEPS = SMLM_TEST_STEPS,
};

typedef struct pad {
	uint32_t	number;
	bool		out;		/* the level that the program gives it */
	bool		level;
} pad_t;

static struct {
	uint64_t	now;		/* steps */
	pad_t		pads[PADS];

	smlm_test_sampler_t	sampler;
	bool		sampler_on;
	bool		sampler_runs;
	uint64_t	sampler_began;
	uint32_t	sampled;

	smlm_test_pair_t	pairs[SMLM_TEST_MOST_PAIRS];
	uint32_t	pair_count;
	bool		wave_high;	/* the first of a pair is its high */
	uint32_t	wave_pad;
	bool		wave_on;
	bool		wave_runs;
	uint64_t	wave_began;

	uint32_t	watched;
	uint32_t	changes;
	uint32_t	changed;	/* when, the last time */
	bool		captures_on;
	uint32_t	*at;
	uint32_t	room;
	uint32_t	interrupts;
} chip = {
	.pads = { { .number = SMLM_ZEPHYR_PULSE_LINE, .level = true },
	    { .number = SMLM_ZEPHYR_PULSE_TRIGGER, .level = true } },
	.watched = SMLM_TEST_NO_PAD,
};

const uint32_t smlm_zephyr_tick_hz = 1000000;

/* ---------------------------------------------------------------------- the pads */

static pad_t *
pad_of(uint32_t number)
{
	for (uint32_t i = 0; i < PADS; i++)
		if (chip.pads[i].number == number)
			return (&chip.pads[i]);
	abort();
}

static uint32_t
bits_of_sampler(void)
{
	return (chip.sampler.bytes * 8);
}

static bool
sample(uint32_t which)
{
	const uint8_t *const bytes = (const uint8_t *)chip.sampler.samples;

	return ((bytes[which / 8] >> (7 - which % 8) & 1) != 0);
}

/* The data out: each bit from its clock on, until the sample is written over it. */
static bool
sampler_level(void)
{
	static bool last;
	const uint64_t period = chip.sampler.divisor;

	if (!chip.sampler_runs)
		return (last);
	if (chip.sampled < bits_of_sampler() &&
	    (chip.now - chip.sampler_began) / period == chip.sampled)
		last = sample(chip.sampled);
	return (last);
}

static bool
wave_level(void)
{
	uint64_t at = (chip.now - chip.wave_began) / STEPS;

	for (uint32_t i = 0; chip.wave_runs && i < chip.pair_count; i++) {
		if (at < chip.pairs[i].low)
			return (chip.wave_high);
		at -= chip.pairs[i].low;
		if (at < chip.pairs[i].high)
			break;
		at -= chip.pairs[i].high;
	}
	return (!chip.wave_high);
}

static bool
level_of(const pad_t *pad)
{
	if (chip.wave_on && chip.wave_pad == pad->number)
		return (wave_level());
	if (chip.sampler_on && chip.sampler.out == pad->number)
		return (sampler_level());
	return (pad->out);
}

static void
note_change(const pad_t *pad)
{
	if (pad->number != chip.watched)
		return;
	chip.changed = (uint32_t)chip.now;
	chip.changes++;
	if (!chip.captures_on)
		return;
	if (chip.interrupts < chip.room)
		chip.at[chip.interrupts] = chip.changed;
	chip.interrupts++;
}

/* ------------------------------------------------------------------- the sampler */

static void
take_sample(void)
{
	uint8_t *const bytes = (uint8_t *)chip.sampler.samples;
	const uint32_t which = chip.sampled;
	const uint8_t bit = (uint8_t)(0x80 >> which % 8);

	if (pad_of(chip.sampler.in)->level)
		bytes[which / 8] |= bit;
	else
		bytes[which / 8] &= (uint8_t)~bit;
	chip.sampled++;
#ifdef SMLM_ZEPHYR_SEED_SAMPLES_LOST
	/* Seeded fault: a controller that stands still for a while at each piece. */
	if (chip.sampled % 512 == 0)
		chip.sampler_began += 6 * STEPS;
#endif
}

static void
move_pads(void)
{
	for (uint32_t i = 0; i < PADS; i++) {
		const bool level = level_of(&chip.pads[i]);

		if (level != chip.pads[i].level) {
			chip.pads[i].level = level;
			note_change(&chip.pads[i]);
		}
	}
}

static void
pass(uint32_t steps)
{
	for (uint32_t passed = 0; passed < steps; passed += QUANTUM) {
		const uint64_t period = chip.sampler.divisor;

		chip.now += QUANTUM;
		move_pads();
		if (chip.sampler_runs && chip.sampled < bits_of_sampler() &&
		    chip.now >= chip.sampler_began + chip.sampled * period + period / 2)
			take_sample();
	}
}

void
smlm_test_sampler_on(const smlm_test_sampler_t *sampler)
{
	chip.sampler = *sampler;
	chip.sampler_on = true;
	chip.sampler_runs = false;
}

void
smlm_test_sampler_start(void)
{
	chip.sampler_runs = true;
	chip.sampler_began = chip.now;
	chip.sampled = 0;
	move_pads();
}

void
smlm_test_sampler_lead(void)
{
	static bool later;

	/* The pulse behind it begins at one sample in one turn and at the next in another. */
	smlm_test_sampler_start();
	later = !later;
	pass(16 * STEPS + (later ? STEPS + QUANTUM : 0));
}

bool
smlm_test_sampler_done(void)
{
	pass(STEPS);
	return (chip.sampled == bits_of_sampler() && chip.now >= chip.sampler_began +
	    (uint64_t)bits_of_sampler() * chip.sampler.divisor);
}

void
smlm_test_sampler_off(void)
{
	chip.sampler_on = false;
	chip.sampler_runs = false;
}

uint32_t
smlm_test_sampler_chain(const smlm_test_sampler_t *sampler, uint32_t turns)
{
	return (turns * sampler->bytes * 8 * sampler->divisor);
}

/* ---------------------------------------------------------- the rest of the chip */

uint64_t
smlm_zephyr_now(void)
{
	pass(STEPS);
	return (chip.now / STEPS);
}

void
smlm_zephyr_put(char byte)
{
	static char said[256];
	static size_t count;

	putchar(byte);
	said[count++] = byte;
	if (byte != '\n' && count < sizeof(said) - 1)
		return;
	said[count] = '\0';
	count = 0;
	if (strstr(said, "pulses: PASSED") != NULL)
		exit(EXIT_SUCCESS);
	if (strstr(said, "pulses: FAILED") != NULL)
		exit(EXIT_FAILURE);
}

void
smlm_test_pulse_ready(void)
{
}

uint32_t
smlm_test_steps(void)
{
	return ((uint32_t)chip.now);
}

uint32_t
smlm_test_mask(void)
{
	return (0);
}

void
smlm_test_unmask(uint32_t before)
{
	(void)before;
}

void
smlm_test_open_pad(uint32_t pad)
{
	pad_of(pad)->out = true;
}

void
smlm_test_driven_pad(uint32_t pad)
{
	pad_of(pad)->out = false;
}

void
smlm_test_pull(uint32_t pad, bool low)
{
	pad_of(pad)->out = !low;
}

bool
smlm_test_pad_high(uint32_t pad)
{
	return (pad_of(pad)->level);
}

void
smlm_test_watch_begin(uint32_t pad)
{
	chip.watched = pad;
	chip.changes = 0;
}

uint32_t
smlm_test_watch_changes(void)
{
	return (chip.changes);
}

void
smlm_test_watch_end(void)
{
	chip.watched = SMLM_TEST_NO_PAD;
}

void
smlm_test_wave_on(uint32_t pad, const smlm_test_pair_t *pairs, uint32_t count)
{
	memcpy(chip.pairs, pairs, count * sizeof(pairs[0]));
	chip.pair_count = count;
	chip.wave_pad = pad;
	chip.wave_high = false;
	chip.wave_on = true;
	chip.wave_runs = false;
}

void
smlm_test_pulse_on(uint32_t pad, uint32_t pulse, bool high)
{
	smlm_test_pair_t pair = { .low = (uint16_t)((pulse + 1) / 2 * 2), .high = 2 };

#ifdef SMLM_ZEPHYR_SEED_PULSE_SHORT
	/* Seeded fault: a pulse that is a step short. */
	pair.low -= 2;
#endif
	smlm_test_wave_on(pad, &pair, 1);
	chip.wave_high = high;
}

void
smlm_test_wave_start(void)
{
	chip.wave_runs = true;
	chip.wave_began = chip.now;
	move_pads();
}

void
smlm_test_wave_off(void)
{
	chip.wave_on = false;
	chip.wave_runs = false;
}

void
smlm_test_captures_begin(uint32_t pad, uint32_t *at, uint32_t room, bool above)
{
	(void)above;
	smlm_test_watch_begin(pad);
	chip.at = at;
	chip.room = room;
	chip.interrupts = 0;
	chip.captures_on = true;
}

smlm_test_captures_t
smlm_test_captures_end(void)
{
	chip.captures_on = false;
	smlm_test_watch_end();
	return ((smlm_test_captures_t){ .interrupts = chip.interrupts });
}

bool
smlm_test_radio_on(void)
{
	return (false);
}

smlm_test_radio_t
smlm_test_radio_now(void)
{
	return ((smlm_test_radio_t){ 0 });
}

uint32_t
smlm_test_radio_sent(void)
{
	return (0);
}

int
main(void)
{
	smlm_zephyr_main();
}
