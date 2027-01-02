/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The port's side of PWM outputs (pwm.h) on a board whose pads are plain pins that a
 * unit has only while it makes a wave there.  Two pads may have one unit, which the
 * board's table gives to one of them at a time.
 *
 * A unit takes a new high time for its next period.  Its period and its divider are
 * written while it stands still: so a new period is a stop, which it makes at the end of
 * the running one, and a start by the handler that it tells of that.  Meanwhile the last
 * call counts: its wave is what the handler starts, and its level is what the pad falls
 * back to once the unit stands.
 *
 * A level in the place of a wave keeps the beat: the unit makes periods without an edge.
 * With no wave before it, it is the pad's own, and the unit stays off.
 *
 * The state of a unit is this file's and in no output's place: an end takes the pad from
 * the unit at once, and the unit runs out its period behind it.
 */

#include "board.h"
#include "pwm.h"
#include "smlm_zephyr.h"

typedef struct unit {
	/*
	 * The wave that it makes, or that it is to make once it has stopped.  Without a
	 * period there is none to come.
	 */
	smlm_zephyr_wave_t	wave;
	uint8_t			pad;
	bool			runs;
	/* It runs for the rest of one period. */
	bool			stops;
} unit_t;

static unit_t units[SMLM_ZEPHYR_PWM_OUTPUTS];

/* The steps of a count as a power of two: the least whose counts hold the period. */
static uint32_t
divider_of(uint32_t period)
{
	uint32_t divider = 0;

	while (period >> divider > SMLM_ZEPHYR_PWM_COUNTS)
		divider++;
	return (divider);
}

/* The unit, which stands still, starts at its wave, on a pad that is driven low. */
static void
begin(uint32_t n)
{
	unit_t *unit = &units[n];
	const uint32_t divider = divider_of(unit->wave.period);

	unit->runs = true;
	smlm_zephyr_unit_begin(n, &(smlm_zephyr_unit_wave_t){ .pad = unit->pad,
	    .divider = divider, .counts = unit->wave.period >> divider,
	    .high = unit->wave.high >> divider });
}

/* Each call asks again, which a unit that is about to stop does not mind. */
static void
ask_stop(uint32_t n)
{
	units[n].stops = true;
	smlm_zephyr_unit_stop(n);
}

void
smlm_zephyr_unit_stopped(uint32_t n)
{
	units[n].runs = false;
	units[n].stops = false;
	if (units[n].wave.period != 0)
		begin(n);
}

/* The pad is the unit's no more, and no wave is to come. */
static void
leave(uint32_t n)
{
	const uint32_t before = smlm_zephyr_unit_lock();

	units[n].wave = (smlm_zephyr_wave_t){ 0 };
	if (units[n].runs) {
#ifndef SMLM_ZEPHYR_SEED_PAD_KEPT
		/* Left out by a seeded fault: a pad that goes on with the wave. */
		smlm_zephyr_unit_leave(n);
#endif
		ask_stop(n);
	}
	smlm_zephyr_unit_unlock(before);
}

void
smlm_pwm_release(void *output)
{
	const uint32_t pad = smlm_number_of(output);

	leave(SMLM_ZEPHYR_PWM_OUTPUT_OF(pad));
	smlm_zephyr_pin_release(pad);
}

void
smlm_pwm_level(void *output, bool high)
{
	const uint32_t pad = smlm_number_of(output);

	leave(SMLM_ZEPHYR_PWM_OUTPUT_OF(pad));
	smlm_zephyr_pin_drive(pad, high);
}

/* High or low throughout, from the end of the running period on. */
static void
set_level(uint32_t n, uint32_t pad, bool high)
{
	unit_t *unit = &units[n];

	if (unit->runs && !unit->stops) {
		smlm_zephyr_unit_high(n, high ? SMLM_ZEPHYR_PWM_COUNTS : 0);
		return;
	}
	unit->wave = (smlm_zephyr_wave_t){ 0 };
	smlm_zephyr_pin_drive(pad, high);
}

static void
set_wave(uint32_t n, uint32_t pad, smlm_zephyr_wave_t wave)
{
	unit_t *unit = &units[n];
	const bool at_once = unit->runs && !unit->stops &&
	    unit->wave.period == wave.period;

	unit->wave = wave;
	unit->pad = (uint8_t)pad;
	if (at_once) {
		smlm_zephyr_unit_high(n, wave.high >> divider_of(wave.period));
		return;
	}
	smlm_zephyr_pin_drive(pad, false);
#ifdef SMLM_ZEPHYR_SEED_PERIOD_AT_ONCE
	/* Seeded fault: a new period is written to a unit that runs. */
	begin(n);
#else
	if (unit->runs)
		ask_stop(n);
	else
		begin(n);
#endif
}

bool
smlm_pwm_wave(void *output, uint32_t period, uint32_t high)
{
	const uint32_t pad = smlm_number_of(output);
	const uint32_t n = SMLM_ZEPHYR_PWM_OUTPUT_OF(pad);
	smlm_zephyr_wave_t wave;
	uint32_t before;

	if (!smlm_zephyr_wave_of(period, high, &wave))
		return (false);
	before = smlm_zephyr_unit_lock();
	if (wave.high == 0 || wave.high == wave.period)
		set_level(n, pad, wave.high != 0);
	else
		set_wave(n, pad, wave);
	smlm_zephyr_unit_unlock(before);
	return (true);
}
