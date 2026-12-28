/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The pads of timed lines as their parts see them: pulse_wire.h. */

#include "pulse_wire.h"

const char *
smlm_pulse_breach_name(smlm_pulse_breach_t breach)
{
	static const char *const names[] = {
		[PULSE_WIRE_HOLDS] = "PULSE_WIRE_HOLDS",
		[PULSE_WRONG_PAD] = "PULSE_WRONG_PAD",
		[PULSE_NOT_ALONE] = "PULSE_NOT_ALONE",
		[PULSE_REPORTED_SOON] = "PULSE_REPORTED_SOON",
	};

	return (names[breach]);
}

static void
breached(smlm_pulse_wire_t *wire, smlm_pulse_breach_t breach)
{
	if (wire->breach == PULSE_WIRE_HOLDS)
		wire->breach = breach;
}

/* The line with that pad among the pads, or PULSE_LINES. */
static uint32_t
line_of(const uint32_t pads[PULSE_LINES], uint32_t pad)
{
	uint32_t line = 0;

	while (line < PULSE_LINES && pads[line] != pad)
		line++;
	return (line);
}

uint32_t
smlm_pulse_wire_line(const smlm_pulse_wire_t *wire, uint32_t pad)
{
	return (line_of(wire->pads, pad));
}

void
smlm_pulse_wire_let_go(smlm_pulse_wire_t *wire, uint32_t pad)
{
	const uint32_t line = line_of(wire->pads, pad);

	if (line == PULSE_LINES)
		breached(wire, PULSE_WRONG_PAD);
	else
		wire->let_go[line] = true;
}

static void
rise(smlm_pulse_wire_t *wire, uint32_t line, uint64_t at)
{
	for (uint32_t i = 0; i < PULSE_LINES; i++)
		if (wire->levels[i] == PULSE_HIGH)
			breached(wire, PULSE_NOT_ALONE);
	wire->rose[line] = at;
}

static void
fall(smlm_pulse_wire_t *wire, uint32_t line, uint64_t at)
{
	if (wire->levels[line] != PULSE_HIGH)
		return;
	if (wire->ready[line].signaled != 0)
		breached(wire, PULSE_REPORTED_SOON);
	wire->pulses[line]++;
	wire->length[line] = (uint32_t)(at - wire->rose[line]);
}

void
smlm_pulse_wire_trigger(smlm_pulse_wire_t *wire, uint32_t pad, bool high,
    uint64_t at)
{
	const uint32_t line = line_of(wire->triggers, pad);

	if (line == PULSE_LINES) {
		breached(wire, PULSE_WRONG_PAD);
		return;
	}
	if (high)
		rise(wire, line, at);
	else
		fall(wire, line, at);
	wire->levels[line] = high ? PULSE_HIGH : PULSE_LOW;
}

bool
smlm_pulse_wire_rests(const smlm_pulse_wire_t *wire)
{
	for (uint32_t line = 0; line < PULSE_LINES; line++)
		if (!wire->let_go[line] || wire->levels[line] != PULSE_LOW)
			return (false);
	return (true);
}
