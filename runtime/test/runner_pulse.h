/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The runners' line of timed pulses, with a part at it that answers a pulse on its
 * trigger as an HC-SR04 does, as far as its maker's sheet says how: a pulse of ten
 * microseconds or more gives the next of its outcomes, round and round, and a
 * shorter one, or none, a reply without a time.  Each outcome is the wait until the
 * echo rose and the echo, both in microseconds, or only the first, or neither, or
 * that the times were lost.  They are made up, and nothing here was read from a
 * real part.
 *
 * A turn at the pad is over once a few attempts, at the exchange that the line
 * refuses for it or at the answer that is not there, have come to nothing.
 *
 * It prints the line of a call (runner_devices.h) and those of a device that lends
 * (runner_streams.h), and signals wherever a further attempt can come to something.
 */

#ifndef SMLM_RUNNER_PULSE_H
#define SMLM_RUNNER_PULSE_H

#include "runner_devices.h"
#include "smlmicro.h"

/* The kind's functions, in the order of its operations' names. */
extern smlm_device_call_t *const runner_pulse_calls[];
extern const smlm_scope_t runner_pulse_scopes[];

/* The state of the image's one line, held by the device that held is. */
void	*runner_pulse_of(const runner_device_state_t *held);

/* The device's reset, which drops the line's outcome. */
void	 runner_pulse_reset(void *state, uint32_t end);

#endif /* !SMLM_RUNNER_PULSE_H */
