/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What every driver of a Pulse.line does, as cases that a test runs over two lines of
 * one recorder that it plays, each with a trigger or without.  They reach the driver as the
 * engine does, through the functions of its device, and look at its ready flags and at
 * the pads.  A recorder is held to the figures of the kind and no closer: a pulse may be
 * late in its end and a time off, each by the kind's slack.  One that cannot count the
 * times while it listens has whole turns, each of which lasts as long as any.
 */

#ifndef SMLM_PULSE_CASES_H
#define	SMLM_PULSE_CASES_H

#include <stdbool.h>
#include <stdint.h>

#include "pulse_wire.h"
#include "smlmicro.h"

/*
 * A recorder under test.  What it does is done, and published to the driver's functions,
 * when the function that plays it returns, and it does nothing else by itself.
 */
typedef struct {
	const smlm_device_t	*device;
	/* What the device's functions are handed for its first two places. */
	void			*lines[PULSE_LINES];
	bool			whole_turns;
	/* The pads, and what makes the recorder new, its lines configured. */
	smlm_pulse_wire_t	*wire;
	void		(*renew)(void);
	/* Whether a start was made whose report has not come. */
	bool		(*at_work)(void);
	/*
	 * The turn goes on until so many microseconds have passed since it began, or
	 * until nothing but its report is left.
	 */
	void		(*play)(uint32_t until);
	/*
	 * It goes on to its end and is reported; how long it lasted, without the work of a
	 * recorder's end behind a turn's time.
	 */
	uint32_t	(*finish)(void);
	/*
	 * The recorder fails to keep the times that are missing, plays the pulse to its
	 * end and reports.  False, with nothing done, where too few are missing for it to
	 * lose one.
	 */
	bool		(*lose)(void);
} smlm_pulse_t;

/*
 * A case answers 0, or the line of the check that the driver failed.  seed is the one
 * of a random run, for the case that has one.
 */
typedef struct {
	const char	*name;
	uint32_t	(*run)(const smlm_pulse_t *recorder, uint32_t seed);
} smlm_pulse_case_t;

enum { SMLM_PULSE_CASES = 17 };

extern const smlm_pulse_case_t smlm_pulse_cases[SMLM_PULSE_CASES];

#endif /* !SMLM_PULSE_CASES_H */
