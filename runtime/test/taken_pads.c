/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The pads of a Pico for board_takes.c, whose load claims a pad and never sets or reads
 * one.
 */

#include <stdlib.h>

#include "analog.h"
#include "board.h"
#include "defs.h"
#include "pwm.h"

void
smlm_pwm_release(void *output SMLM_UNUSED)
{
}

void
smlm_pwm_level(void *output SMLM_UNUSED, bool high SMLM_UNUSED)
{
	abort();
}

bool
smlm_pwm_wave(void *output SMLM_UNUSED, uint32_t period SMLM_UNUSED,
    uint32_t high SMLM_UNUSED)
{
	abort();
}

const uint32_t smlm_analog_greatest = 4095;

void
smlm_analog_claim(uint32_t input SMLM_UNUSED)
{
}

uint32_t
smlm_analog_count(uint32_t input SMLM_UNUSED,
    smlm_analog_scale_t scale SMLM_UNUSED)
{
	abort();
}

void
smlm_rp2_converter_on(void)
{
}

bool
smlm_rp2_converted(uint32_t input SMLM_UNUSED, uint32_t *count SMLM_UNUSED)
{
	abort();
}
