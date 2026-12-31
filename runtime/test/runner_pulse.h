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
 * that the times were lost.
 *
 * At a line that states no trigger the part shares the line's one wire, and is a DHT11
 * for a pulse that such a sensor answers (dht.h) and a DHT22 for a shorter one.  A reply
 * begins with the pulse, or with a time of 0 for none, and a pulse that neither answers
 * leaves the part silent.  The DHT22's first outcomes are a whole answer of 40 bits, no answer, one
 * that comes late and that the turn's end cuts, a wire that it holds low from its answer
 * on, one that it holds low for good, a whole answer again and lost times; those behind
 * them, and the DHT11's, are readings that a library takes or refuses.
 *
 * All of it is made up, and nothing here was read from a real part.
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

/*
 * The state of the image's one line, held by the device that held is, with a trigger or
 * without.
 */
void	*runner_pulse_of(const runner_device_state_t *held, bool has_trigger);

/* The device's reset, which drops the line's outcome. */
void	 runner_pulse_reset(void *state, uint32_t end);

#endif /* !SMLM_RUNNER_PULSE_H */
