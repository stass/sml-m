/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A recorder of timed pulses of which nothing is ever asked, for a test that links a
 * board's table: no program of the test has a line on it.
 */

#include <stdlib.h>

#include "no_buses.h"
#include "recorder.h"
#include "smlm_zephyr.h"

bool		no_pulses_at_work;
smlm_bus_t	smlm_zephyr_recorder_unit;
smlm_ready_t	smlm_zephyr_recorder_ready[SMLM_ZEPHYR_PULSE_LINES];

bool
smlm_zephyr_recorder_quiet(void)
{
	return (!no_pulses_at_work);
}

void
smlm_zephyr_recorder_attach(smlm_pulse_line_t *line)
{
	(void)line;
	abort();
}

uint32_t
smlm_zephyr_recorder_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	(void)bindings;
	(void)index;
	abort();
}
