/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the driver of the PWM outputs keeps, over a model of the slices: an output's
 * place is as large as its entry states; once an engine is given up with loads that
 * are due, no wrap of a slice reads or writes its arena; and a pad that the engine held
 * as a wave is released when the next one configures another output of the slice.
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

typedef enum { NOBODY, PROCESSOR, SLICE, ANOTHER_DEVICE } user_t;
static user_t users[SMLM_CHIP_PADS];
/* The level that the processor has given each pad. */
static bool levels[SMLM_CHIP_PADS];
static struct {
	smlm_rp2_wave_t	wave;	/* its level as it was written last */
	uint32_t	half;	/* whose level that is; the other's is 0 */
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

bool
pwm_block_given(uint32_t pad)
{
	return (*user_of(pad) == SLICE);
}

void
pwm_block_level(uint32_t number, uint32_t pad, uint32_t level)
{
	CHECK(SMLM_CHIP_PWM_COUNTER_OF(pad) == number);
	slices[number].wave.level = (uint16_t)level;
	slices[number].half = pad % 2;
}

void
pwm_block_load(uint32_t number, uint32_t pad, const smlm_rp2_wave_t *wave)
{
	CHECK(SMLM_CHIP_PWM_COUNTER_OF(pad) == number);
	slices[number].wave = *wave;
	slices[number].half = pad % 2;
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
	*user_of(pin) = PROCESSOR;
	levels[pin] = high;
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

enum { FIRST = 5, SECOND = 8, PERIOD = 100000, HIGH = 25000, MARK = 0xA5,
	ANOTHERS = 17 };

/* Two outputs that one engine has beside each other, and those of engines in turn. */
#define	SMLM_PWM_UNIT_FIRST	0
#define	SMLM_PWM_UNIT_SECOND	1
enum { OUTPUTS = 2 };
#define	SMLM_PWM_UNIT_GP0	2
#define	SMLM_PWM_UNIT_GP1	3
#define	SMLM_PWM_UNIT_GP2	4
#define	SMLM_PWM_UNIT_GP16	5
#define	SMLM_PWM_UNIT_GP32	6
#define	SMLM_PWM_UNIT_GP40	7
static const smlm_device_t entries[] = {
	SMLM_RP2_PWM_ENTRY(FIRST, "D5", FIRST)
	SMLM_RP2_PWM_ENTRY(SECOND, "D8", SECOND)
	SMLM_RP2_PWM_ENTRY(GP0, "GP0", 0)
	SMLM_RP2_PWM_ENTRY(GP1, "GP1", 1)
	SMLM_RP2_PWM_ENTRY(GP2, "GP2", 2)
	SMLM_RP2_PWM_ENTRY(GP16, "GP16", 16)
#ifdef SMLM_RP2350B
	SMLM_RP2_PWM_ENTRY(GP32, "GP32", 32)
	SMLM_RP2_PWM_ENTRY(GP40, "GP40", 40)
#endif
};
enum { ENTRIES = sizeof(entries) / sizeof(entries[0]) };

/* An engine's memory: the place of each output between marks. */
typedef struct arena {
	struct {
		alignas(8) uint8_t	place[sizeof(smlm_rp2_output_t)];
		uint8_t			mark[8];
	} of[ENTRIES];
} arena_t;

static void
begin(arena_t *arena)
{
	memset(arena, MARK, sizeof(*arena));
	for (uint32_t i = 0; i < ENTRIES; i++) {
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
	for (uint32_t i = 0; i < ENTRIES; i++)
		CHECK(marked(arena->of[i].mark, sizeof(arena->of[i].mark)));
}

/* Whether the pad's slice has the pad and makes the wave. */
static bool
makes(uint32_t pad, uint32_t period, uint32_t high)
{
	const uint32_t number = SMLM_CHIP_PWM_COUNTER_OF(pad);
	smlm_rp2_wave_t wave;

	CHECK(smlm_rp2_wave_of(period, high, &wave));
	return (*user_of(pad) == SLICE && slices[number].half == pad % 2 &&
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

/*
 * An engine makes a wave on its output first and is given up, whose holder ends under
 * end, while a wave is held on GP2 too, of another slice, and while GP17 is another
 * device's.  The next engine makes a wave on its output next: left has the first pad
 * from that configuration on, at the level of the end, and every other pad is as it was.
 */
static void
in_turn(uint32_t first, uint32_t end, uint32_t next, user_t left)
{
	static arena_t given_up, arena;
	const uint32_t pad = smlm_number_of(entries[first].state);
	user_t configured;

	begin(&given_up);
	configure(&given_up, first);
	configure(&given_up, SMLM_PWM_UNIT_GP2);
	CHECK(set(&given_up, first, PERIOD, HIGH) &&
	    set(&given_up, SMLM_PWM_UNIT_GP2, PERIOD, HIGH));
	every_slice_wraps();
	entries[first].reset(given_up.of[first].place, end);
	quiesce();
	*user_of(ANOTHERS) = ANOTHER_DEVICE;
	begin(&arena);
	configure(&arena, next);
	configured = *user_of(pad);
	CHECK(set(&arena, next, 2 * PERIOD, HIGH));
	every_slice_wraps();
	CHECK(makes(smlm_number_of(entries[next].state), 2 * PERIOD, HIGH));
	check(!makes(pad, 2 * PERIOD, HIGH),
	    "the first engine's pad carries the next one's wave", __LINE__);
	check(configured == left && *user_of(pad) == left,
	    "the first engine's pad at the next one's configuration", __LINE__);
	CHECK(left != PROCESSOR ||
	    levels[pad] == (end == SMLM_KINDS_END_Pwm_output_high));
	CHECK(makes(2, PERIOD, HIGH) && *user_of(ANOTHERS) == ANOTHER_DEVICE);
	quiesce();
}

static void
test_in_turn(void)
{
	const uint32_t hold = SMLM_KINDS_END_Pwm_output_hold;

	/* The same half of the slice, and the other. */
	in_turn(SMLM_PWM_UNIT_GP0, hold, SMLM_PWM_UNIT_GP16, NOBODY);
	in_turn(SMLM_PWM_UNIT_GP16, hold, SMLM_PWM_UNIT_GP0, NOBODY);
	in_turn(SMLM_PWM_UNIT_GP0, hold, SMLM_PWM_UNIT_GP1, NOBODY);
	/* A level is the processor's, and the slice has the pad no more. */
	in_turn(SMLM_PWM_UNIT_GP0, SMLM_KINDS_END_Pwm_output_low,
	    SMLM_PWM_UNIT_GP16, PROCESSOR);
	in_turn(SMLM_PWM_UNIT_GP0, SMLM_KINDS_END_Pwm_output_high,
	    SMLM_PWM_UNIT_GP16, PROCESSOR);
#ifdef SMLM_RP2350B
	/* The slices of the pads from 32 on have eight pads between their pairs. */
	in_turn(SMLM_PWM_UNIT_GP32, hold, SMLM_PWM_UNIT_GP40, NOBODY);
#endif
}

int
main(void)
{
	test_life();
	test_given_up();
	test_in_turn();
	return (0);
}
