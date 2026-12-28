/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of PWM outputs: pwm.h.  An output that is configured, or whose
 * holder ended under release, is not driven until the next set.
 */

#include "pwm.h"

const uint8_t smlm_pwm_every_end[SMLM_KINDS_ENDS_Pwm_output] = {
	SMLM_KINDS_END_Pwm_output_high, SMLM_KINDS_END_Pwm_output_hold,
	SMLM_KINDS_END_Pwm_output_low, SMLM_KINDS_END_Pwm_output_release,
};

/* A high time from 0 to the period leaves a period that is no negative number. */
static uint64_t
pwm_set(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	const int32_t period = (int32_t)first, high = (int32_t)second;

	(void)third;
#ifndef SMLM_PWM_SEED_PASSED_ON
	if (high < 0 || high > period)
		return (SMLM_KINDS_ERROR_Pwm_output_set_Range);
#endif
	if (!smlm_pwm_wave(state, (uint32_t)period, (uint32_t)high))
		return (SMLM_KINDS_ERROR_Pwm_output_set_Range);
	return (0);
}

void
smlm_pwm_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	smlm_pwm_place_t *const place = storage;

	(void)ready;
	(void)strings;
	(void)parameters;
	(void)end;
	if (place != NULL)
		place->pad = (uint8_t)smlm_number_of(state);
	smlm_pwm_release(place != NULL ? storage : state);
}

void
smlm_pwm_reset(void *state, uint32_t end)
{
	switch (end) {
	case SMLM_KINDS_END_Pwm_output_hold:
		break;
	case SMLM_KINDS_END_Pwm_output_low:
		smlm_pwm_level(state, false);
		break;
	case SMLM_KINDS_END_Pwm_output_high:
		smlm_pwm_level(state, true);
		break;
	default:
		smlm_pwm_release(state);
		break;
	}
}

smlm_kinds_calls_Pwm_output_t smlm_pwm_calls = {
	[SMLM_KINDS_OPERATION_Pwm_output_set] = pwm_set,
};
