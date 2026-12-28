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
		[PULSE_DRIVEN_HIGH] = "PULSE_DRIVEN_HIGH",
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

bool
smlm_pulse_wire_on_itself(const smlm_pulse_wire_t *wire, uint32_t line)
{
	return (wire->triggers[line] == wire->pads[line]);
}

static void
begin_pulse(smlm_pulse_wire_t *wire, uint32_t line, uint64_t at)
{
	for (uint32_t i = 0; i < PULSE_LINES; i++)
		if (wire->plays_now[i])
			breached(wire, PULSE_NOT_ALONE);
	wire->plays_now[line] = true;
	wire->began[line] = at;
}

static void
end_pulse(smlm_pulse_wire_t *wire, uint32_t line, uint64_t at)
{
	if (!wire->plays_now[line])
		return;
	if (wire->ready[line].signaled != 0)
		breached(wire, PULSE_REPORTED_SOON);
	wire->plays_now[line] = false;
	wire->pulses[line]++;
	wire->length[line] = (uint32_t)(at - wire->began[line]);
}

void
smlm_pulse_wire_set(smlm_pulse_wire_t *wire, uint32_t pad,
    smlm_pulse_level_t level, uint64_t at)
{
	const uint32_t heard = line_of(wire->pads, pad),
	    played = line_of(wire->triggers, pad);

	if (heard < PULSE_LINES) {
		wire->lines[heard] = level;
		if (level == PULSE_HIGH)
			breached(wire, PULSE_DRIVEN_HIGH);
		else if (level == PULSE_LOW && played != heard)
			breached(wire, PULSE_WRONG_PAD);
	} else if (played == PULSE_LINES || level == PULSE_LET_GO) {
		breached(wire, PULSE_WRONG_PAD);
	}
	if (played == PULSE_LINES)
		return;
	wire->levels[played] = level;
	if (level == (played == heard ? PULSE_LOW : PULSE_HIGH))
		begin_pulse(wire, played, at);
	else
		end_pulse(wire, played, at);
}

smlm_pulse_play_t
smlm_pulse_wire_seen(const smlm_pulse_wire_t *wire, uint32_t line,
    uint32_t pulse, const smlm_pulse_play_t *play)
{
	smlm_pulse_play_t seen = { .count = 0 };
	bool high = play->high;
	uint32_t i = 0;

	if (pulse == 0 || !smlm_pulse_wire_on_itself(wire, line))
		return (*play);
	/* What the part does meanwhile is seen as far as it lasts. */
	for (; i < play->count && play->at[i] <= pulse; i++)
		high = !high;
	if (high)
		seen.at[seen.count++] = pulse;
	for (; i < play->count && seen.count < PULSE_CHANGES_MOST; i++)
		seen.at[seen.count++] = play->at[i];
	return (seen);
}

bool
smlm_pulse_wire_rests(const smlm_pulse_wire_t *wire)
{
	for (uint32_t line = 0; line < PULSE_LINES; line++)
		if (wire->lines[line] != PULSE_LET_GO || wire->levels[line] !=
		    (smlm_pulse_wire_on_itself(wire, line) ? PULSE_LET_GO : PULSE_LOW))
			return (false);
	return (true);
}
