/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' loudspeaker: the driver of every port (ports/pins/samples.h) over hardware
 * that plays by the runner's clock, a run in 8 of its ticks, and needs one run of silence
 * before it is heard.  It prints its calls as runner_devices.h states, its openings and
 * closes as runner_streams.h does, and the end that it goes to as an output of waves does.
 * Time passes for it at the readings of the clock alone, so a program that waits for its
 * signal, with no other wait that moves the clock on, waits for good.
 */

#ifndef SMLM_RUNNER_SOUND_H
#define SMLM_RUNNER_SOUND_H

#include <stdint.h>

#include "runner_devices.h"
#include "smlmicro.h"

/* Makes *device, an entry with its name, the image's one loudspeaker, held by held. */
void	runner_sound_of(const runner_device_state_t *held, smlm_device_t *device);

/* The clock has come to now, in ticks of a thousandth of a second. */
void	runner_sound_until(uint64_t now);

#endif /* !SMLM_RUNNER_SOUND_H */
