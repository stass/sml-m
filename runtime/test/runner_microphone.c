/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "runner_microphone.h"

#include <inttypes.h>
#include <stdio.h>

#include "runner_streams.h"
#include "samples_input.h"

enum { RECORD = SMLM_KINDS_OPERATION_Samples_input_record,
	TAKE = SMLM_KINDS_OPERATION_Samples_input_take };

enum { RUN_TICKS = SMLM_SAMPLES_HEARD_RUN * 1000 / SMLM_SAMPLES_HEARD_A_SECOND };

/* The one that holds the microphone. */
static runner_device_state_t	holder;

/* The hardware: the input that it hears for, or null, when its run ends, and its time. */
static smlm_samples_input_t	*hearing;
static uint64_t			 ends_at, moment;

/* The second of the room: when the clap in it begins, its echo, and the quiet again. */
enum { SECOND = 1000, CLAP_AT = 200, ECHO_AT = 224, QUIET_AT = 384 };
/* How far the levels go to each side of their middle: 54, 100 and 84 decibels. */
enum { QUIET = 10, CLAP = 2000, ECHO = 316 };

static int32_t
strength_at(uint64_t when)
{
	const uint64_t into = when % SECOND;

	if (into < CLAP_AT || into >= QUIET_AT)
		return (QUIET);
	return (into < ECHO_AT ? CLAP : ECHO);
}

static void
hardware_open(smlm_samples_input_t *input)
{
	(void)input;
	hearing = NULL;
}

static void
hardware_start(smlm_samples_input_t *input)
{
	hearing = input;
	ends_at = moment + RUN_TICKS;
}

static void
hardware_stop(smlm_samples_input_t *input)
{
	(void)input;
	hearing = NULL;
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

static const smlm_samples_source_t hardware = {
	.settling_runs = 1, .least_decibels = 34, .greatest_factor = 8, .open = hardware_open,
	.start = hardware_start, .stop = hardware_stop, .lock = hardware_lock,
	.unlock = hardware_unlock
};

void
runner_microphone_until(uint64_t now)
{
	while (hearing != NULL && ends_at <= now) {
		const int32_t strength = strength_at(ends_at - 1);

		for (uint32_t i = 0; i < SMLM_SAMPLES_HEARD_RUN; i++)
			hearing->runs[0][i] = (int16_t)(i % 4 < 2 ?
			    strength : -strength);
		ends_at += RUN_TICKS;
		smlm_samples_heard(hearing, hearing->runs[0]);
	}
	moment = now;
}

static uint64_t
listen(void *state, uint32_t what, uint32_t second, uint32_t third)
{
	const uint64_t status = smlm_samples_input_calls
	    [SMLM_KINDS_OPERATION_Samples_input_listen](state, what, second, third);

	runner_print_act(&holder, "called", SMLM_KINDS_OPERATION_Samples_input_listen);
	printf(" %" PRId32 " = %" PRIu64 "\n", (int32_t)what, status);
	return (status);
}

static uint64_t
loudness(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	const uint64_t answer = smlm_samples_input_calls
	    [SMLM_KINDS_OPERATION_Samples_input_loudness](state, first, second, third);

	runner_print_act(&holder, "called", SMLM_KINDS_OPERATION_Samples_input_loudness);
	printf(" = %" PRIu32 " %" PRId32 "\n", (uint32_t)answer, (int32_t)(answer >> 32));
	return (answer);
}

static uint64_t
record(void *state, uint32_t length, uint32_t second, uint32_t third)
{
	const uint64_t status = smlm_samples_input_calls[RECORD](state, length,
	    second, third);

	runner_print_act(&holder, "called", RECORD);
	printf(" %" PRId32 " = %" PRIu64 "\n", (int32_t)length, status);
	return (status);
}

static uint64_t
take_open(void *state, uint32_t first, uint32_t second, uint32_t third,
    smlm_lent_t *lent)
{
	const uint64_t status = smlm_samples_input_scopes[TAKE].open(state,
	    first, second, third, lent);

	if (status == 0) {
		runner_print_opening(&holder, TAKE, status, lent);
	} else {
		/* An error beside what is lost, which a Lost alone says. */
		runner_print_act(&holder, "opened", TAKE);
		printf(" = declined %" PRIu32 " %" PRIu32 "\n", (uint32_t)status,
		    (uint32_t)(status >> 32));
	}
	return (status);
}

static void
take_close(void *state, uint32_t count)
{
	runner_print_act(&holder, "closed", TAKE);
	puts(" whole");
	smlm_samples_input_scopes[TAKE].close(state, count);
}

static void
reset(void *state, uint32_t end)
{
	printf("%" PRIu32 " 0 left %" PRIu32 " drop\n", holder.slot, holder.place);
	smlm_samples_input_reset(state, end);
}

static smlm_device_call_t *const calls[SMLM_KINDS_OPERATIONS_Samples_input] = {
	[SMLM_KINDS_OPERATION_Samples_input_listen] = listen,
	[SMLM_KINDS_OPERATION_Samples_input_loudness] = loudness,
	[RECORD] = record };
static const smlm_scope_t scopes[SMLM_KINDS_OPERATIONS_Samples_input] = {
	[TAKE] = { .open = take_open, .close = take_close } };

void
runner_microphone_of(const runner_device_state_t *held, smlm_device_t *device)
{
	const char *const name = device->name;
	smlm_ready_t *const ready = device->ready;
	const smlm_kind_t *const kind = device->kind;

	holder = *held;
	*device = (smlm_device_t)SMLM_SAMPLES_INPUT_ENTRY(device->unit, name, &hardware,
	    ready);
	device->kind = kind;
	device->calls = calls;
	device->scopes = scopes;
	device->reset = reset;
}
