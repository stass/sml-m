/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' microphone: the driver of every port (ports/pins/samples_input.h) over
 * hardware that hears by the runner's clock, a run in 8 of its ticks.  The room around it
 * is quiet at 54 decibels but for a clap in each second, which begins 200 ticks into it:
 * 100 decibels for 24 ticks, and behind them an echo of 84 for 160.  It prints its calls
 * as runner_devices.h states, and its end as an output of waves does.  Time passes for it
 * at the readings of the clock alone.
 */

#ifndef SMLM_RUNNER_MICROPHONE_H
#define SMLM_RUNNER_MICROPHONE_H

#include <stdint.h>

#include "runner_devices.h"
#include "smlmicro.h"

/* Makes *device, an entry with its name, the image's one microphone, held by held. */
void	runner_microphone_of(const runner_device_state_t *held, smlm_device_t *device);

/* The clock has come to now, in ticks of a thousandth of a second. */
void	runner_microphone_until(uint64_t now);

#endif /* !SMLM_RUNNER_MICROPHONE_H */
