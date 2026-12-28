/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of timed pulses: pulse.h.  The unit has every rule of an exchange; this
 * judges what a program asks for and what a recorder reports, and says which case of
 * the kind each answer of the unit is.
 */

#include <stddef.h>

#include "pulse.h"

/* The time that the unit is told at every call. */
enum { NO_CLOCK = 0 };

enum { TIME_BYTES = sizeof(uint16_t) };

/* The unit's error of a turn whose times are lost. */
enum { TIMES_LOST = SMLM_BUS_DRIVER_ERRORS };

const uint8_t smlm_pulse_every_end[SMLM_KINDS_ENDS_Pulse_line] = {
	SMLM_KINDS_END_Pulse_line_finish };

/* The unit's functions of a device take its client, which begins the line. */
static_assert(offsetof(smlm_pulse_line_t, client) == 0,
    "a line's state begins with its client");

void
smlm_pulse_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_pulse_recorder_t *recorder = state;
	const uint32_t trigger = (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_Pulse_line_trigger];
	smlm_pulse_line_t *line = storage;

	(void)strings;
	(void)end;
	line->client.bus = recorder->unit;
	line->client.bytes = (uint8_t *)line->room;
#ifdef SMLM_PULSE_SEED_ROOM_BEHIND
	/* Seeded fault: the last time of the room is not of the place. */
	line->client.bytes += TIME_BYTES;
#endif
	line->client.ready = ready;
	line->client.size = sizeof(line->room);
	line->client.part = (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_Pulse_line_line];
#ifndef SMLM_PULSE_SEED_NONE_HANDED_ON
	line->played = trigger == SMLM_NONE ? line->client.part : trigger;
#else
	/* Seeded fault: a pad that the line leaves out is handed on as an entry's place. */
	line->played = trigger;
#endif
#ifdef SMLM_PULSE_SEED_PADS_EXCHANGED
	/* Seeded fault: the pulse goes to the pad that is listened to. */
	line->client.part = line->played;
	line->played = (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_Pulse_line_line];
#endif
	recorder->attach(line);
}

/* A negative number is more, as a word, than any that is in the range. */
static bool
in_range(uint32_t pulse, uint32_t count)
{
#ifdef SMLM_PULSE_SEED_PULSE_TO_THE_TURN
	/* Seeded fault: a pulse that can end behind its turn. */
	return (pulse <= SMLM_PULSE_TURN && count <= SMLM_PULSE_TIMES);
#elif defined(SMLM_PULSE_SEED_ONE_TIME_MORE)
	/* Seeded fault: a count beyond the room, which the unit then declines. */
	return (pulse <= SMLM_PULSE_LONGEST && count <= SMLM_PULSE_TIMES + 1);
#else
	return (pulse <= SMLM_PULSE_LONGEST && count <= SMLM_PULSE_TIMES);
#endif
}

static uint64_t
exchange(void *state, uint32_t pulse, uint32_t count, uint32_t third)
{
	smlm_lent_t lent;

	(void)third;
	if (!in_range(pulse, count))
		return (SMLM_KINDS_ERROR_Pulse_line_exchange_Range);
	if (smlm_bus_lend_room(state, count * TIME_BYTES, &lent) !=
	    SMLM_BUS_LENT)
		return (SMLM_KINDS_ERROR_Pulse_line_exchange_Busy);
	lent.room[0] = (uint8_t)pulse;
	lent.room[1] = (uint8_t)(pulse >> 8);
	smlm_bus_accept(state, TIME_BYTES, NO_CLOCK);
	return (0);
}

static uint64_t
open_answer(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	switch (smlm_bus_lend_reply(state, lent)) {
	case SMLM_BUS_LENT:
#ifdef SMLM_PULSE_SEED_REPLY_COPIED
		{
			/* Seeded fault: what is lent is a copy. */
			static uint8_t copy[SMLM_PULSE_TIMES * TIME_BYTES];

			for (uint32_t i = 0; i < lent->length; i++)
				copy[i] = lent->bytes[i];
			lent->bytes = copy;
		}
#endif
		return (0);
	case SMLM_BUS_EMPTY:
	case SMLM_BUS_BUSY:	/* the reply is lent already */
#ifdef SMLM_PULSE_SEED_LOSS_UNTOLD
	/* Seeded fault: lost times are told as no outcome yet. */
	case TIMES_LOST:
#endif
		return (SMLM_KINDS_ERROR_Pulse_line_answer_Empty);
	default:
		return (SMLM_KINDS_ERROR_Pulse_line_answer_Lost);
	}
}

/* The turn is of the first in the queue until the unit has the report. */
void
smlm_pulse_report(smlm_bus_t *unit, uint32_t times)
{
#ifdef SMLM_PULSE_SEED_REPORT_TRUSTED
	/* Seeded fault: a reply of as many times as the recorder says. */
	const bool lost = times == SMLM_PULSE_LOST;
#else
	const bool lost = times > smlm_pulse_asked(unit->first);
#endif

	smlm_bus_report(unit, lost ? TIMES_LOST : 0,
	    lost ? 0 : times * TIME_BYTES, NO_CLOCK);
}

smlm_kinds_calls_Pulse_line_t smlm_pulse_calls = {
	[SMLM_KINDS_OPERATION_Pulse_line_answer] = NULL,
	[SMLM_KINDS_OPERATION_Pulse_line_exchange] = exchange };

smlm_kinds_scopes_Pulse_line_t smlm_pulse_scopes = {
	[SMLM_KINDS_OPERATION_Pulse_line_answer] = { .open = open_answer,
	    .close = smlm_bus_taken },
	[SMLM_KINDS_OPERATION_Pulse_line_exchange] = { .open = NULL } };
