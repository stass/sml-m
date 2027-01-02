/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The runners' loudspeaker: see runner_sound.h. */

#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>

#include "runner_sound.h"
#include "runner_streams.h"
#include "samples.h"

enum { CUT = SMLM_KINDS_OPERATION_Samples_output_cut,
	OVER = SMLM_KINDS_OPERATION_Samples_output_over,
	SEND = SMLM_KINDS_OPERATION_Samples_output_send,
	SEND_RECORDED = SMLM_KINDS_OPERATION_Samples_output_sendRecorded };

enum { RUN_TICKS = SMLM_SAMPLES_RUN * 1000 / SMLM_SAMPLES_A_SECOND };

/* The one that holds the loudspeaker. */
static runner_device_state_t	holder;

/* The hardware: how many runs it has, when the first of them ends, and its time. */
static smlm_samples_output_t	*playing;
static uint32_t			 runs;
static uint64_t			 ends_at, moment;

static void
hardware_open(smlm_samples_output_t *output)
{
	playing = output;
	runs = 0;
}

static bool
hardware_stopped(smlm_samples_output_t *output)
{
	(void)output;
	return (runs == 0);
}

static void
hardware_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	(void)output;
	(void)run;
	assert(runs < SMLM_SAMPLES_RUNS);
	if (runs++ == 0)
		ends_at = moment + RUN_TICKS;
}

static void
hardware_stop(smlm_samples_output_t *output)
{
	(void)output;
	assert(runs == 0);
}

static uint32_t
hardware_lock(void)
{
	return (0);
}

static void
hardware_unlock(uint32_t before)
{
	(void)before;
}

static const smlm_samples_port_t hardware = {
	.silent_runs = 1, .open = hardware_open, .stopped = hardware_stopped,
	.start = hardware_start, .stop = hardware_stop, .lock = hardware_lock,
	.unlock = hardware_unlock
};

void
runner_sound_until(uint64_t now)
{
	while (runs > 0 && ends_at <= now) {
		moment = ends_at;
		ends_at += RUN_TICKS;
		runs--;
		smlm_samples_ended(playing);
	}
	moment = now;
}

static uint64_t
called(void *state, uint32_t operation)
{
	const uint64_t status = smlm_samples_calls[operation](state, 0, 0, 0);

	runner_print_act(&holder, "called", operation);
	printf(" = %" PRIu32, (uint32_t)status);
	if (operation == OVER)
		printf(" %" PRIu32, (uint32_t)(status >> 32));
	putchar('\n');
	return (status);
}

static uint64_t
cut(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	(void)first;
	(void)second;
	(void)third;
	return (called(state, CUT));
}

static uint64_t
over(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	(void)first;
	(void)second;
	(void)third;
	return (called(state, OVER));
}

/* The room that is lent. */
static const uint8_t	*room;

static uint64_t
opened(void *state, uint32_t operation, smlm_lent_t *lent)
{
	const uint64_t status = smlm_samples_scopes[operation].open(state, 0, 0,
	    0, lent);

	if (status == 0)
		room = lent->room;
	runner_print_opening(&holder, operation, status, lent);
	return (status);
}

static void
closed(void *state, uint32_t operation, uint32_t count)
{
	runner_print_act(&holder, "closed", operation);
	runner_print_bytes("sent", room, count);
	smlm_samples_scopes[operation].close(state, count);
}

static void
discarded(void *state, uint32_t operation)
{
	runner_print_act(&holder, "closed", operation);
	puts(" nothing");
	smlm_samples_scopes[operation].discard(state);
}

static uint64_t
send_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (opened(state, SEND, lent));
}

static void
send_close(void *state, uint32_t count)
{
	closed(state, SEND, count);
}

static void
send_discard(void *state)
{
	discarded(state, SEND);
}

static uint64_t
recorded_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	(void)first;
	(void)second;
	(void)third;
	return (opened(state, SEND_RECORDED, lent));
}

static void
recorded_close(void *state, uint32_t count)
{
	closed(state, SEND_RECORDED, count);
}

static void
recorded_discard(void *state)
{
	discarded(state, SEND_RECORDED);
}

static void
reset(void *state, uint32_t end)
{
	printf("%" PRIu32 " 0 left %" PRIu32 " %s\n", holder.slot, holder.place,
	    end == SMLM_KINDS_END_Samples_output_cut ? "cut" : "finish");
	smlm_samples_reset(state, end);
}

static smlm_device_call_t *const calls[SMLM_KINDS_OPERATIONS_Samples_output] = {
	[CUT] = cut, [OVER] = over };
static const smlm_scope_t scopes[SMLM_KINDS_OPERATIONS_Samples_output] = {
	[SEND] = { .open = send_open, .close = send_close,
	    .discard = send_discard },
	[SEND_RECORDED] = { .open = recorded_open, .close = recorded_close,
	    .discard = recorded_discard } };

void
runner_sound_of(const runner_device_state_t *held, smlm_device_t *device)
{
	const char *const name = device->name;
	smlm_ready_t *const ready = device->ready;
	const smlm_kind_t *const kind = device->kind;

	holder = *held;
	*device = (smlm_device_t)SMLM_SAMPLES_ENTRY(device->unit, name, &hardware,
	    ready);
	device->kind = kind;
	device->calls = calls;
	device->scopes = scopes;
	device->reset = reset;
}
