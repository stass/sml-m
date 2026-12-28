/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses (recorder.h) under the one driver of its lines (pulse.h),
 * over a unit that plays a pulse and a controller that samples a pad into memory by
 * itself (smlm_zephyr.h).
 *
 * The controller takes a sample at one pace for the whole of a turn, whatever was asked
 * for and whatever the wire does, and makes one interrupt, at its end.  There the samples
 * become the times, by one pass over them, in which no error adds up.  A sample that was
 * taken behind the turn's time is no part of it, however late the handler runs.
 *
 * All of a turn but its asking runs in the controller's handler, the start too, which
 * holds every other handler back for as long as the controller has to be ahead of the
 * pulse.  The engine's thread keeps the handler out by the lock.
 */

#include "pins.h"
#include "pulse_samples.h"
#include "recorder.h"

static_assert(offsetof(smlm_zephyr_timed_line_t, line) == 0,
    "a line's place begins with its state");

/* A turn's last sample is taken behind the end of the longest pulse. */
static_assert((SMLM_ZEPHYR_SAMPLE_WORDS * 32 - SMLM_ZEPHYR_SAMPLES_AHEAD) *
    SMLM_ZEPHYR_SAMPLE_US >= SMLM_PULSE_TURN, "a turn that ends within its pulse");

/* The age at which a turn is a broken chip's or a broken firmware's. */
enum { TURN_STANDS_MS = 1000 };
static_assert(SMLM_PULSE_TURN / 1000 < TURN_STANDS_MS / 4,
    "a turn that is far from too old");

/* What the turn at the hardware does. */
typedef enum turn : uint8_t {
	NONE,		/* no turn */
	ASKED,		/* the handler is to begin it */
	SAMPLED
} turn_t;

static struct {
	uint64_t	began;		/* the turn's start */
	uint8_t		known;		/* the sample at which its pulse began */
	turn_t		turn;
} work;

smlm_ready_t smlm_zephyr_recorder_ready[SMLM_ZEPHYR_PULSE_LINES];

/* The pads in the line's state are entries of the table before this and pads behind it. */
void
smlm_zephyr_recorder_attach(smlm_pulse_line_t *line)
{
	const uint32_t heard =
	    smlm_number_of(smlm_board.devices[line->client.part].state);
	const uint32_t played =
	    smlm_number_of(smlm_board.devices[line->played].state);

	line->client.part = heard;
	line->played = played;
	smlm_zephyr_recorder_open(heard);
	if (played != heard)
		smlm_zephyr_recorder_drive(played);
	if (SMLM_ZEPHYR_PULSE_CLOCK != SMLM_ZEPHYR_NO_PAD)
		smlm_zephyr_recorder_drive(SMLM_ZEPHYR_PULSE_CLOCK);
}

static void
begin(smlm_zephyr_timed_line_t *at)
{
	const smlm_bus_client_t *const client = &at->line.client;
	const smlm_zephyr_recorder_turn_t turn = {
		.samples = at->samples,
		.words = SMLM_ZEPHYR_SAMPLE_WORDS,
		.clock = SMLM_ZEPHYR_PULSE_CLOCK,
#ifndef SMLM_ZEPHYR_SEED_TRIGGER_RECORDED
		.heard = client->part,
#else
		/* Seeded fault: the pad that the pulse is played on. */
		.heard = at->line.played,
#endif
		.played = at->line.played,
		.high = at->line.played != client->part,
		.pulse = smlm_pulse_length(client),
	};

	work.turn = SAMPLED;
	work.known = (uint8_t)smlm_zephyr_recorder_begin(&turn);
}

/*
 * The times of a turn.  The pulse began at the known sample or at the next, which a line
 * that has it on its own pad shows; else the known one is a sample early at the most.
 */
static uint32_t
times_of(const smlm_zephyr_timed_line_t *at)
{
	const smlm_bus_client_t *const client = &at->line.client;
	uint32_t from = work.known, end;

#ifndef SMLM_ZEPHYR_SEED_FIRST_ALWAYS_KNOWN
	/* Left out by a seeded fault: a pulse that began at the next sample. */
	if (at->line.played == client->part)
		from = smlm_pulse_samples_first(at->samples, from);
#endif
#ifndef SMLM_ZEPHYR_SEED_LATE_CUT
	end = from + SMLM_ZEPHYR_TURN_SAMPLES;
#else
	/* Seeded fault: what was taken behind the turn's time is of the turn. */
	end = SMLM_ZEPHYR_SAMPLE_WORDS * 32;
#endif
#ifndef SMLM_ZEPHYR_SEED_COUNT_ASKED
	return (smlm_pulse_samples_times(at->samples, from, end, SMLM_ZEPHYR_SAMPLE_US,
	    (uint16_t *)(void *)client->bytes, smlm_pulse_asked(client)));
#else
	/* Seeded fault: the times that were asked for, and not those that came. */
	(void)smlm_pulse_samples_times(at->samples, from, end, SMLM_ZEPHYR_SAMPLE_US,
	    (uint16_t *)(void *)client->bytes, smlm_pulse_asked(client));
	return (smlm_pulse_asked(client));
#endif
}

static void
recorder_start(smlm_bus_t *unit, const smlm_bus_client_t *client)
{
	(void)unit;
	(void)client;
	work.began = smlm_zephyr_now();
	work.turn = ASKED;
	smlm_zephyr_recorder_pend();
}

static uint32_t
recorder_lock(smlm_bus_t *unit)
{
	(void)unit;
	return (smlm_zephyr_recorder_lock());
}

static void
recorder_unlock(smlm_bus_t *unit, uint32_t before)
{
	(void)unit;
	smlm_zephyr_recorder_unlock(before);
}

static const smlm_bus_driver_t driver = { .start = recorder_start,
	.abort = smlm_bus_no_abort, .alarm = smlm_bus_no_alarm, .lock = recorder_lock,
	.unlock = recorder_unlock };

smlm_bus_t smlm_zephyr_recorder_unit = SMLM_BUS_UNTIMED(&driver);

/*
 * The controller's handler: a turn is to begin, or one has ended.  An interrupt without
 * either, which stayed pending behind what it told of, is none.  Behind the end both blocks
 * are off, so nothing writes the samples any more, and the report may start the next turn.
 */
void
smlm_zephyr_recorder_event(void)
{
	smlm_zephyr_timed_line_t *const at =
	    (smlm_zephyr_timed_line_t *)(void *)smlm_zephyr_recorder_unit.first;
	uint32_t words = 0;

	if (work.turn == ASKED) {
		begin(at);
		return;
	}
	if (work.turn == NONE)
		return;
#ifndef SMLM_ZEPHYR_SEED_ANY_END
	if (!smlm_zephyr_recorder_ended(&words))
		return;
#else
	/* Seeded fault: any interrupt taken for the end. */
	(void)smlm_zephyr_recorder_ended(&words);
#endif
#ifdef SMLM_ZEPHYR_SEED_TURN_NEVER_REPORTS
	/* Seeded fault: the turn stands behind its end. */
	return;
#endif
#ifdef SMLM_ZEPHYR_SEED_SHORT_IS_WHOLE
	/* Seeded fault: samples that were never taken are read as the line's. */
	words = SMLM_ZEPHYR_SAMPLE_WORDS;
#endif
	work.turn = NONE;
	smlm_pulse_report(&smlm_zephyr_recorder_unit,
	    words == SMLM_ZEPHYR_SAMPLE_WORDS ? times_of(at) : SMLM_PULSE_LOST);
	smlm_zephyr_doorbell_ring();
}

bool
smlm_zephyr_recorder_stands(void)
{
	const uint64_t bound = (uint64_t)smlm_zephyr_tick_hz * TURN_STANDS_MS / 1000;
	const uint32_t before = smlm_zephyr_recorder_lock();
	const bool stands = work.turn != NONE &&
	    smlm_zephyr_now() - work.began >= bound;

	smlm_zephyr_recorder_unlock(before);
	return (stands);
}

bool
smlm_zephyr_recorder_quiet(void)
{
#ifdef SMLM_ZEPHYR_SEED_QUIET_AT_ONCE
	/* Seeded fault: the controller still writes the samples. */
	return (true);
#endif
	return (smlm_bus_quiet(&smlm_zephyr_recorder_unit));
}

/* A pad of a PWM channel is another unit's, and its level the channel's. */
static bool
reached(const smlm_unit_binding_t *line, uint32_t parameter)
{
	const uint32_t entry = (uint32_t)line->parameters[parameter];
	uint32_t pad;

	/* A line that names no trigger pulses its own pad. */
	if (entry == SMLM_NONE)
		return (true);
	pad = smlm_number_of(smlm_board.devices[entry].state);
#ifdef SMLM_ZEPHYR_SEED_PADS_ANYWHERE
	/* Seeded fault: every pad is taken for one that the blocks reach. */
	return (true);
#endif
	return (smlm_zephyr_pulse_reaches(pad) && !smlm_zephyr_has_channel(pad));
}

uint32_t
smlm_zephyr_recorder_check(const smlm_unit_bindings_t *bindings, uint32_t *index)
{
	smlm_unit_binding_t line;

	for (uint32_t i = 0; i < bindings->count; i++) {
		bindings->at(bindings->of, i, &line);
		if (!reached(&line, SMLM_KINDS_PARAMETER_Pulse_line_line) ||
		    !reached(&line, SMLM_KINDS_PARAMETER_Pulse_line_trigger)) {
			*index = i;
			return (SMLM_ZEPHYR_PULSE_PAD_NOT_REACHED);
		}
	}
	return (0);
}
