/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' line of timed pulses: see runner_pulse.h. */

#include <inttypes.h>
#include <stdio.h>

#include "pulse.h"
#include "runner_pulse.h"
#include "runner_streams.h"
#include "smlm_kind_Pulse_line.h"

/* The part's least pulse, and the attempts that a turn lasts. */
enum { LEAST_PULSE = 10, TURN_ATTEMPTS = 3 };

enum { TIME_BYTES = 2, PART_TIMES = 2 };

/*
 * What the part answers: an echo in the midst of its range, a near one, and one
 * that is longer than any in its range; the ends of the range, each as far beyond as
 * a recorder's time may be off and a microsecond further; an echo under way as the
 * pulse began; an echo that did not end, none at all, and times that were lost.
 */
typedef struct {
	uint8_t		count;		/* of times */
	bool		lost;
	uint16_t	times[PART_TIMES];
} outcome_t;

static const outcome_t outcomes[] = {
	{ .count = 2, .times = { 450, 5800 } },
	{ .count = 2, .times = { 450, 1160 } },
	{ .count = 2, .times = { 450, 38000 } },
	{ .count = 2, .times = { 450, 116 } },
	{ .count = 2, .times = { 450, 23200 } },
	{ .count = 2, .times = { 450, 112 } },
	{ .count = 2, .times = { 450, 111 } },
	{ .count = 2, .times = { 450, 23204 } },
	{ .count = 2, .times = { 450, 23205 } },
	{ .count = 2, .times = { 0, 5800 } },
	{ .count = 1, .times = { 450 } },
	{ .count = 0 },
	{ .lost = true },
};

typedef struct {
	runner_device_state_t	device;		/* serial counts the outcomes */
	uint32_t		attempts_left;	/* until the turn is over */
	bool			pending;	/* an outcome waits for its take */
	bool			lost;
} pulse_line_t;

static pulse_line_t	line;

void *
runner_pulse_of(const runner_device_state_t *held)
{
	line = (pulse_line_t){ .device = *held };
	return (&line);
}

void
runner_pulse_reset(void *state, uint32_t end)
{
	pulse_line_t *l = state;

	(void)end;
	l->device.out = false;
	l->pending = false;
}

/* Whether the turn is under way, which each attempt that asks brings nearer its end. */
static bool
at_the_pad(pulse_line_t *l)
{
	if (l->attempts_left == 0)
		return (false);
	l->attempts_left--;
	smlm_device_ready(l->device.ready);
	return (true);
}

static void
play(pulse_line_t *l, uint32_t pulse, uint32_t count)
{
	const outcome_t *outcome;

	l->device.held_count = 0;
	l->lost = false;
	if (pulse < LEAST_PULSE)
		return;
	outcome = &outcomes[l->device.serial++ %
	    (sizeof(outcomes) / sizeof(*outcomes))];
	l->lost = outcome->lost;
	for (uint32_t i = 0; i < outcome->count && i < count; i++) {
		l->device.held[TIME_BYTES * i] = (uint8_t)outcome->times[i];
		l->device.held[TIME_BYTES * i + 1] =
		    (uint8_t)(outcome->times[i] >> 8);
		l->device.held_count += TIME_BYTES;
	}
}

static uint64_t
exchange(void *state, uint32_t pulse, uint32_t count, uint32_t c)
{
	pulse_line_t *l = state;
	uint32_t status = 0;

	(void)c;
	if (pulse > SMLM_PULSE_LONGEST || count > SMLM_PULSE_TIMES)
		status = SMLM_KINDS_ERROR_Pulse_line_exchange_Range;
	else if (l->device.out || at_the_pad(l) || l->pending)
		status = SMLM_KINDS_ERROR_Pulse_line_exchange_Busy;
	if (status == 0) {
		play(l, pulse, count);
		l->pending = true;
		l->attempts_left = TURN_ATTEMPTS;
		smlm_device_ready(l->device.ready);
	}
	runner_print_act(&l->device, "called",
	    SMLM_KINDS_OPERATION_Pulse_line_exchange);
	printf(" %" PRId32 " %" PRId32 " = %" PRIu32 "\n", (int32_t)pulse,
	    (int32_t)count, status);
	return (status);
}

static uint64_t
answer_open(void *state, uint32_t a, uint32_t b, uint32_t c, smlm_lent_t *lent)
{
	pulse_line_t *l = state;
	uint32_t status = 0;

	(void)a;
	(void)b;
	(void)c;
	if (l->device.out || at_the_pad(l) || !l->pending)
		status = SMLM_KINDS_ERROR_Pulse_line_answer_Empty;
	else if (l->lost)
		status = SMLM_KINDS_ERROR_Pulse_line_answer_Lost;
	if (status == SMLM_KINDS_ERROR_Pulse_line_answer_Lost) {
		l->pending = false;
	} else if (status == 0) {
		l->device.out = true;
		*lent = (smlm_lent_t){ .bytes = l->device.held,
		    .length = l->device.held_count };
	}
	runner_print_opening(&l->device, SMLM_KINDS_OPERATION_Pulse_line_answer,
	    status, lent);
	return (status);
}

static void
answer_close(void *state, uint32_t count)
{
	pulse_line_t *l = state;

	(void)count;
	l->device.out = false;
	l->pending = false;
	runner_print_act(&l->device, "closed",
	    SMLM_KINDS_OPERATION_Pulse_line_answer);
	puts(" whole");
}

smlm_device_call_t *const runner_pulse_calls[] = {
	[SMLM_KINDS_OPERATION_Pulse_line_answer] = NULL,
	[SMLM_KINDS_OPERATION_Pulse_line_exchange] = exchange };

const smlm_scope_t runner_pulse_scopes[] = {
	[SMLM_KINDS_OPERATION_Pulse_line_answer] = { .open = answer_open,
	    .close = answer_close },
	[SMLM_KINDS_OPERATION_Pulse_line_exchange] = { .open = NULL } };
