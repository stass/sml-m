/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The times of a pad out of samples of its level, taken at one pace by a serial
 * controller's data in: a bit for each sample, the earliest the highest of its byte.
 */

#ifndef SMLM_PULSE_SAMPLES_H
#define	SMLM_PULSE_SAMPLES_H

#include <stdint.h>

/*
 * How long the pad was low, high, low and so on from the sample numbered from on, in
 * microseconds, at most count times and each only once its stretch has ended.  A first
 * time of 0 says that the pad was high.  samples has whole words, period is the
 * microseconds from one sample to the next, and the last sample is before the one numbered
 * end, no more than 65535 microseconds behind the first.  Answers how many times there are.
 *
 * Each time is the difference of two places in the samples, so no error adds up: it is
 * off by less than one period.
 */
uint32_t	smlm_pulse_samples_times(const uint32_t *samples, uint32_t from,
		    uint32_t end, uint32_t period, uint16_t *times,
		    uint32_t count);

/*
 * The sample from which the times of a turn count.  A pulse that is played beside the
 * samples begins at the one numbered known or, where its edge falls between the two, at the
 * next.  A line that has the pulse on its own pad shows which, by being high and then low;
 * any other gives known, which is then a sample early at the most.
 */
uint32_t	smlm_pulse_samples_first(const uint32_t *samples, uint32_t known);

#endif /* !SMLM_PULSE_SAMPLES_H */
