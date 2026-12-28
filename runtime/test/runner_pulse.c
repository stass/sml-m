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

/*
 * The least pulse, in microseconds, that a part on a trigger answers, a DHT22 and a
 * DHT11, and the attempts that a turn lasts.
 */
enum { LEAST_PULSE = 10, LEAST_OF_DHT22 = 1000, LEAST_OF_DHT11 = 18000,
	TURN_ATTEMPTS = 3 };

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

/*
 * What the part on the line's own wire does behind the pulse: how many of its times end
 * within the turn, how long it waits before the first of them ends, and its 40 bits, the
 * first in front.
 */
enum { WHOLE = 83, READING_BYTES = 5 };	/* the times of a whole answer */

typedef struct {
	bool		held;		/* low for good, the pulse too */
	bool		lost;
	uint32_t	waits;
	uint32_t	count;
	uint8_t		bits[READING_BYTES];
} answer_t;

/*
 * A DHT22's.  Behind the first seven, which show what a wire can do: the examples of its
 * maker's sheets, of which one has a sum that does not fit; the ends of its ranges and a
 * step beyond each; and a DHT11's reading.
 */
static const answer_t dht22_answers[] = {
	{ .waits = 30, .count = WHOLE, .bits = { 0x02, 0x8c, 0x01, 0x5f, 0xee } },
	{ .count = 0 },
	{ .waits = 63260, .count = 5 },
	{ .waits = 30, .count = 1 },
	{ .held = true },
	{ .waits = 40, .count = WHOLE, .bits = { 0x02, 0x8c, 0x01, 0x5f, 0xee } },
	{ .lost = true },
	{ .waits = 30, .count = WHOLE, .bits = { 0x02, 0x92, 0x01, 0x0d, 0xa2 } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x02, 0x92, 0x01, 0x0d, 0xb2 } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x02, 0x8c, 0x80, 0x65, 0x73 } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x03, 0xe8, 0x03, 0x20, 0x0e } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x03, 0xe9, 0x03, 0x20, 0x0f } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x03, 0xe8, 0x03, 0x21, 0x0f } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x00, 0x00, 0x81, 0x90, 0x11 } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x00, 0x00, 0x81, 0x91, 0x12 } },
	{ .waits = 30, .count = WHOLE, .bits = { 0x21, 0x00, 0x1a, 0x00, 0x3b } },
};

/*
 * A DHT11's, whose pulse is longer: an example of its maker's sheet, no answer, a sum
 * that does not fit, tenths of a degree and ten of them, a temperature below zero, the
 * ends of its ranges and a step beyond each, a second byte that is not 0, and a DHT22's
 * reading.
 */
static const answer_t dht11_answers[] = {
	{ .waits = 13, .count = WHOLE, .bits = { 0x21, 0x00, 0x1a, 0x00, 0x3b } },
	{ .count = 0 },
	{ .waits = 13, .count = WHOLE, .bits = { 0x21, 0x00, 0x1a, 0x00, 0x3a } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x21, 0x00, 0x1a, 0x09, 0x44 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x21, 0x00, 0x1a, 0x0a, 0x45 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x21, 0x00, 0x0a, 0x81, 0xac } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x05, 0x00, 0x14, 0x80, 0x99 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x05, 0x00, 0x14, 0x81, 0x9a } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x04, 0x00, 0x14, 0x00, 0x18 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x64, 0x00, 0x3c, 0x00, 0xa0 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x64, 0x00, 0x3c, 0x01, 0xa1 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x65, 0x00, 0x3c, 0x00, 0xa1 } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x21, 0x01, 0x1a, 0x00, 0x3c } },
	{ .waits = 13, .count = WHOLE, .bits = { 0x02, 0x8c, 0x01, 0x5f, 0xee } },
};

typedef struct {
	runner_device_state_t	device;		/* serial counts the outcomes */
	bool			has_trigger;
	uint8_t			times[TIME_BYTES * SMLM_PULSE_TIMES];
	uint32_t		attempts_left;	/* until the turn is over */
	bool			pending;	/* an outcome waits for its take */
	bool			lost;
} pulse_line_t;

static pulse_line_t	line;

void *
runner_pulse_of(const runner_device_state_t *held, bool has_trigger)
{
	line = (pulse_line_t){ .device = *held, .has_trigger = has_trigger };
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

/* One more time of the reply, where fewer than were asked for are there. */
static void
keep(pulse_line_t *l, uint32_t count, uint32_t time)
{
	if (l->device.held_count == TIME_BYTES * count)
		return;
	l->times[l->device.held_count++] = (uint8_t)time;
	l->times[l->device.held_count++] = (uint8_t)(time >> 8);
}

static void
play_on_trigger(pulse_line_t *l, uint32_t pulse, uint32_t count)
{
	const outcome_t *outcome;

	if (pulse < LEAST_PULSE)
		return;
	outcome = &outcomes[l->device.serial++ %
	    (sizeof(outcomes) / sizeof(*outcomes))];
	l->lost = outcome->lost;
	for (uint32_t i = 0; i < outcome->count; i++)
		keep(l, count, outcome->times[i]);
}

/* The time of a whole answer in this place: two that begin it, the bits and a low one. */
static uint32_t
time_of_answer(const answer_t *answer, uint32_t at)
{
	const uint32_t bit = (at - 3) / 2;

	if (at < 3)
		return (80);
	if (at % 2 != 0)
		return (50);
	return ((answer->bits[bit / 8] << bit % 8 & 0x80) != 0 ? 70 : 27);
}

static void
play_on_line(pulse_line_t *l, uint32_t pulse, uint32_t count)
{
	const answer_t *answer = &(const answer_t){ .count = 0 };

	if (pulse >= LEAST_OF_DHT11)
		answer = &dht11_answers[l->device.serial++ %
		    (sizeof(dht11_answers) / sizeof(*dht11_answers))];
	else if (pulse >= LEAST_OF_DHT22)
		answer = &dht22_answers[l->device.serial++ %
		    (sizeof(dht22_answers) / sizeof(*dht22_answers))];
	l->lost = answer->lost;
	if (l->lost || answer->held)
		return;
	keep(l, count, pulse);
	for (uint32_t i = 0; i < answer->count; i++)
		keep(l, count, i == 0 ? answer->waits : time_of_answer(answer, i));
}

static void
play(pulse_line_t *l, uint32_t pulse, uint32_t count)
{
	l->device.held_count = 0;
	l->lost = false;
	if (l->has_trigger)
		play_on_trigger(l, pulse, count);
	else
		play_on_line(l, pulse, count);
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
		*lent = (smlm_lent_t){ .bytes = l->times,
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
