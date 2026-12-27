/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The waves that this port's outputs make, for a runner on the host that runs the
 * programs of the libraries against them (runner_devices.c).
 */

#ifndef SMLM_RP2040_RUNNER_WAVES_H
#define	SMLM_RP2040_RUNNER_WAVES_H

#include <stdbool.h>
#include <stdint.h>

#include "pwm_wave.h"

static bool
runner_wave_made(uint32_t period, uint32_t high)
{
	smlm_rp2040_wave_t wave;

	return (smlm_rp2040_wave_of(period, high, &wave));
}

#endif /* !SMLM_RP2040_RUNNER_WAVES_H */
