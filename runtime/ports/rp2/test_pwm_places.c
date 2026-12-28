/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the driver of the PWM outputs keeps, over a model of the slices: an output's
 * place is as large as its entry states, and once an engine is given up with loads
 * that are due, no wrap of a slice reads or writes its arena.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "pwm_model.h"
#include "rp2.h"

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	printf("line %d: %s\n", line, text);
	exit(1);
}

/* ---- the slices and the pads ---- */

typedef enum { NOBODY, PROCESSOR, SLICE } user_t;
static user_t users[SMLM_CHIP_PADS];
static struct {
	smlm_rp2040_wave_t	wave;	/* its level as it was written last */
	bool			asked;
	bool			wrapped;
} slices[SMLM_CHIP_PWM_COUNTERS];
static bool listens;

static user_t *
user_of(uint32_t pad)
{
	check(pad < SMLM_CHIP_PADS, "a pad that the chip has", __LINE__);
	return (&users[pad]);
}

void
pwm_block_give_pad(uint32_t pad, bool to_slice)
{
	*user_of(pad) = to_slice ? SLICE : PROCESSOR;
}

void
pwm_block_level(uint32_t number, uint32_t pad, uint32_t level)
{
	CHECK(SMLM_CHIP_PWM_COUNTER_OF(pad) == number);
	slices[number].wave.level = (uint16_t)level;
}

void
pwm_block_load(uint32_t number, uint32_t pad, const smlm_rp2040_wave_t *wave)
{
	CHECK(SMLM_CHIP_PWM_COUNTER_OF(pad) == number);
	slices[number].wave = *wave;
}

uint32_t
pwm_block_come(void)
{
	uint32_t come = 0;

	for (uint32_t i = 0; i < SMLM_CHIP_PWM_COUNTERS; i++)
		if (slices[i].asked && slices[i].wrapped)
			come |= 1u << i;
	return (come);
}

void
pwm_block_forget_wrap(uint32_t number)
{
	slices[number].wrapped = false;
}

bool
pwm_block_asked(uint32_t number)
{
	return (slices[number].asked);
}

void
pwm_block_ask(uint32_t number)
{
	slices[number].asked = true;
}

void
pwm_block_withdraw(uint32_t number)
{
	slices[number].asked = false;
}

void
pwm_block_listen(void)
{
	listens = true;
}

void
smlm_pin_release(uint32_t pin)
{
	*user_of(pin) = NOBODY;
}

void
smlm_pin_drive(uint32_t pin, bool high)
{
	(void)high;
	*user_of(pin) = PROCESSOR;
}

static void
every_slice_wraps(void)
{
	for (uint32_t i = 0; i < SMLM_CHIP_PWM_COUNTERS; i++) {
		slices[i].wrapped = true;
		if (listens && pwm_block_come() != 0)
			smlm_rp2_pwm_irq();
	}
}

/* As the port's quiesce has it. */
static void
quiesce(void)
{
	for (uint32_t i = 0; i < SMLM_CHIP_PWM_COUNTERS; i++)
		slices[i].asked = false;
	listens = false;
}

/* ---- engines ---- */

enum { FIRST = 5, SECOND = 8, PERIOD = 100000, HIGH = 25000, MARK = 0xA5 };

static const smlm_device_t entries[] = {
#define	SMLM_PWM_UNIT_FIRST	0
#define	SMLM_PWM_UNIT_SECOND	1
	SMLM_RP2_PWM_ENTRY(FIRST, "D5", FIRST)
	SMLM_RP2_PWM_ENTRY(SECOND, "D8", SECOND)
};
enum { OUTPUTS = sizeof(entries) / sizeof(entries[0]) };

/* An engine's memory: the place of each output between marks. */
typedef struct arena {
	struct {
		alignas(8) uint8_t	place[sizeof(smlm_rp2_output_t)];
		uint8_t			mark[8];
	} of[OUTPUTS];
} arena_t;

static void
begin(arena_t *arena)
{
	memset(arena, MARK, sizeof(*arena));
	for (uint32_t i = 0; i < OUTPUTS; i++) {
		CHECK(entries[i].storage.fixed == sizeof(arena->of[i].place));
		memset(arena->of[i].place, 0, entries[i].storage.fixed);
	}
}

static void
configure(arena_t *arena, uint32_t output)
{
	entries[output].configure(entries[output].state, NULL,
	    arena->of[output].place, NULL, NULL,
	    SMLM_KINDS_END_Pwm_output_hold);
}

static bool
set(arena_t *arena, uint32_t output, uint32_t period, uint32_t high)
{
	return ((uint32_t)entries[output].calls[
	    SMLM_KINDS_OPERATION_Pwm_output_set](arena->of[output].place, period,
	    high, 0) == 0);
}

static bool
marked(const void *from, size_t bytes)
{
	const uint8_t *byte = from;

	for (size_t i = 0; i < bytes; i++)
		if (byte[i] != MARK)
			return (false);
	return (true);
}

static void
between_marks(const arena_t *arena)
{
	for (uint32_t i = 0; i < OUTPUTS; i++)
		CHECK(marked(arena->of[i].mark, sizeof(arena->of[i].mark)));
}

/* Whether the pad's slice has the pad and makes the wave. */
static bool
makes(uint32_t pad, uint32_t period, uint32_t high)
{
	const uint32_t number = SMLM_CHIP_PWM_COUNTER_OF(pad);
	smlm_rp2040_wave_t wave;

	CHECK(smlm_rp2040_wave_of(period, high, &wave));
	return (*user_of(pad) == SLICE &&
	    slices[number].wave.counts == wave.counts &&
	    slices[number].wave.divider == wave.divider &&
	    slices[number].wave.level == wave.level);
}

/* ---- the cases ---- */

/* An output's life in a place of the entry's size, and one beside it. */
static void
test_life(void)
{
	static arena_t arena;

	begin(&arena);
	for (uint32_t i = 0; i < OUTPUTS; i++)
		configure(&arena, i);
	CHECK(set(&arena, 0, PERIOD, HIGH) && set(&arena, 1, PERIOD, PERIOD / 2));
	CHECK(*user_of(FIRST) == NOBODY && *user_of(SECOND) == NOBODY);
	every_slice_wraps();
	CHECK(makes(FIRST, PERIOD, HIGH) && makes(SECOND, PERIOD, PERIOD / 2));
	/* A level alone is no load; another period is one, and the last set counts. */
	CHECK(set(&arena, 0, PERIOD, 2 * HIGH) && !pwm_block_asked(
	    SMLM_CHIP_PWM_COUNTER_OF(FIRST)));
	CHECK(makes(FIRST, PERIOD, 2 * HIGH));
	CHECK(set(&arena, 0, 3 * PERIOD, HIGH) && set(&arena, 0, 2 * PERIOD, HIGH));
	CHECK(!makes(FIRST, 2 * PERIOD, HIGH));
	every_slice_wraps();
	CHECK(makes(FIRST, 2 * PERIOD, HIGH) && makes(SECOND, PERIOD, PERIOD / 2));
	/* A load that is due goes with its output's end. */
	CHECK(set(&arena, 0, PERIOD, HIGH));
	entries[0].reset(arena.of[0].place, SMLM_KINDS_END_Pwm_output_release);
	every_slice_wraps();
	CHECK(*user_of(FIRST) == NOBODY && makes(SECOND, PERIOD, PERIOD / 2));
	between_marks(&arena);
	quiesce();
}

/*
 * An engine is given up with a load due on each of its outputs, whose holders end
 * under hold.  The next has another arena and one output alone.
 */
static void
test_given_up(void)
{
	static arena_t given_up, next;

	begin(&given_up);
	for (uint32_t i = 0; i < OUTPUTS; i++) {
		configure(&given_up, i);
		CHECK(set(&given_up, i, PERIOD, HIGH));
	}
	for (uint32_t i = 0; i < OUTPUTS; i++)
		entries[i].reset(given_up.of[i].place,
		    SMLM_KINDS_END_Pwm_output_hold);
	quiesce();
	memset(&given_up, MARK, sizeof(given_up));
	every_slice_wraps();
	begin(&next);
	configure(&next, 1);
	CHECK(set(&next, 1, 2 * PERIOD, HIGH));
	every_slice_wraps();
	CHECK(makes(SECOND, 2 * PERIOD, HIGH));
	CHECK(marked(&given_up, sizeof(given_up)));
	between_marks(&next);
	quiesce();
}

int
main(void)
{
	test_life();
	test_given_up();
	return (0);
}
