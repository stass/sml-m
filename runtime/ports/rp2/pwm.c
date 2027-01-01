/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's PWM outputs (pwm.h): a pad's counter is its slice, of which no other
 * output of an engine is meanwhile.
 *
 * The datasheet gives the slice (the RP2040's 4.5.2, the RP2350's 12.5.2).  It takes
 * the level and the last count of a period from their registers at the instant it
 * wraps, and its divider when that is written.  So a level alone is changed by one
 * write.  Everything else is loaded only while the slice gives a level of 0: the call
 * writes that level and asks for the interrupt of the next wrap, and the handler, with
 * the pad low for a whole period, loads the rest and moves the counter to its last
 * value, so that the new wave begins at the next count.
 *
 * What the driver keeps of an output is in the output's place, and a slice has a word
 * that leads there.  A call and the handler share the place and the slice's bit of
 * the interrupt enable, which each writes with the block's atomic writes.  The bit
 * is on while a load is due, and the place is the call's while it is off.  The
 * handler follows a slice's word only while the bit is on, so behind the port's
 * quiesce, which clears every bit, no word is followed, whatever memory it leads to.
 */

#include <stdatomic.h>

#include "board.h"
#include "pwm_block.h"
#include "rp2.h"

static smlm_rp2_output_t *outputs[SMLM_CHIP_PWM_COUNTERS];
#ifdef SMLM_RP2_SEED_STATIC_ROOM
/* Seeded fault: a room that every program pays for, whatever it names. */
static volatile uint8_t room[256];
#endif

/* A period of one count makes no wrap: the board's, no word of the datasheet. */
static const smlm_rp2_wave_t idle = { .counts = 2, .divider = 1 };

/* The wrap of each slice that has a load due. */
void
smlm_rp2_pwm_irq(void)
{
	const uint32_t due = pwm_block_come();

	for (uint32_t i = 0; i < SMLM_CHIP_PWM_COUNTERS; i++) {
		smlm_rp2_output_t *const output = outputs[i];

#ifndef SMLM_RP2_SEED_EVERY_WORD_FOLLOWED
		if ((due >> i & 1u) == 0)
			continue;
#else
		/* Seeded fault: a word is followed whose load nobody waits for. */
		if (due == 0 || output == NULL)
			continue;
#endif
		pwm_block_give_pad(output->place.pad, true);
		pwm_block_load(i, output->place.pad, &output->wave);
		output->due = false;
		pwm_block_withdraw(i);
	}
}

/* The slice of an output, none of whose loads the handler looks at any more. */
static uint32_t
take(const smlm_rp2_output_t *output)
{
	const uint32_t number = SMLM_CHIP_PWM_COUNTER_OF(output->place.pad);

	pwm_block_withdraw(number);
	atomic_signal_fence(memory_order_seq_cst);
	return (number);
}

/* The slice is at rest, the pad having been taken from it. */
static void
stop(smlm_rp2_output_t *output, uint32_t number)
{
	pwm_block_load(number, output->place.pad, &idle);
	output->wave = (smlm_rp2_wave_t){ 0 };
	output->due = false;
#ifdef SMLM_RP2_SEED_STATIC_ROOM
	room[number] = 1;
#endif
	pwm_block_listen();
}

/*
 * The slice reaches no pad but the output's.  A slice appears on every pad that
 * selects it, on each of its halves, and one engine has one output of it: so another
 * pad that still selects it was held by an engine that is gone.
 */
static void
free_pads(const smlm_rp2_output_t *output, uint32_t number)
{
#ifndef SMLM_RP2_SEED_SLICE_LEFT_ON_PAD
	/* Left out by a seeded fault: the other pad carries what the slice does next. */
	for (uint32_t pad = 0; pad < SMLM_CHIP_PADS; pad++)
		if (pad != output->place.pad &&
		    SMLM_CHIP_PWM_COUNTER_OF(pad) == number &&
		    pwm_block_given(pad))
			smlm_pin_release(pad);
#else
	(void)output;
	(void)number;
#endif
}

void
smlm_pwm_release(void *handed)
{
	smlm_rp2_output_t *const output = handed;
	const uint32_t number = take(output);

	free_pads(output, number);
#ifndef SMLM_RP2_SEED_RELEASE_DRIVES
	smlm_pin_release(output->place.pad);
#else
	/* Seeded fault: the pad stays driven, low, which looks released. */
	smlm_pin_drive(output->place.pad, false);
	pwm_block_give_pad(output->place.pad, false);
#endif
	stop(output, number);
}

/* The processor's pin has the level before the pad is given to it. */
void
smlm_pwm_level(void *handed, bool high)
{
	smlm_rp2_output_t *const output = handed;
	const uint32_t number = take(output);

	smlm_pin_drive(output->place.pad, high);
	pwm_block_give_pad(output->place.pad, false);
	stop(output, number);
}

bool
smlm_pwm_wave(void *handed, uint32_t period, uint32_t high)
{
	smlm_rp2_output_t *const output = handed;
	const uint32_t pad = output->place.pad;
	const uint32_t number = SMLM_CHIP_PWM_COUNTER_OF(pad);
	smlm_rp2_wave_t *const wave = &output->wave;
	smlm_rp2_wave_t next;

	if (!smlm_rp2_wave_of(period, high, &next))
		return (false);
	/* A pad held at a level has no period: the running one goes on. */
	if (wave->counts != 0 && (high == 0 || high == period)) {
		next = *wave;
		next.level = high == 0 ? 0 : next.counts;
	}
	if (!pwm_block_asked(number) && next.counts == wave->counts &&
	    next.divider == wave->divider) {
		*wave = next;
		pwm_block_level(number, pad, next.level);
		return (true);
	}
	(void)take(output);
#ifdef SMLM_RP2_SEED_WAVE_AT_ONCE
	if (wave->counts != 0 && !output->due) {
		*wave = next;
		pwm_hw->slice[number].div = (uint32_t)next.divider <<
		    PWM_CH0_DIV_INT_LSB;
		pwm_hw->slice[number].top = next.counts - 1u;
		pwm_block_level(number, pad, next.level);
		return (true);
	}
#endif
	*wave = next;
	if (!output->due) {
		output->due = true;
		pwm_block_level(number, pad, 0);
		/* A wrap before this need not have taken the level of 0. */
		pwm_block_forget_wrap(number);
	}
	outputs[number] = output;
	atomic_signal_fence(memory_order_seq_cst);
	pwm_block_ask(number);
	return (true);
}
