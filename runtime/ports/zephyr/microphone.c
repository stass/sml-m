/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The microphone of a board (microphone.h) under the one driver of an input of samples
 * (samples_input.h), over a converter that fills memory by itself (smlm_zephyr.h).
 */

#include "microphone.h"
#include "smlm_zephyr.h"

static_assert(SMLM_SAMPLES_HEARD_RUNS == 2, "the converter fills two runs in turn");
static_assert(SMLM_ZEPHYR_MICROPHONE_BITS <= 16, "a count is a level");

/* The one that the converter fills the runs of, or null. */
static smlm_samples_input_t *listener;

smlm_ready_t smlm_zephyr_microphone_ready;

static void
microphone_open(smlm_samples_input_t *input)
{
	(void)input;
	smlm_zephyr_microphone_open();
}

static void
microphone_start(smlm_samples_input_t *input)
{
	listener = input;
	smlm_zephyr_microphone_start(input->runs[0], input->runs[1],
	    SMLM_SAMPLES_HEARD_RUN, SMLM_SAMPLES_HEARD_A_SECOND);
}

static void
microphone_stop(smlm_samples_input_t *input)
{
	(void)input;
	smlm_zephyr_microphone_stop();
	listener = NULL;
}

void
smlm_zephyr_microphone_full(uint32_t run)
{
	smlm_samples_heard(listener, listener->runs[run]);
	smlm_zephyr_doorbell_ring();
}

/* The converter tells no more than that one run at the least is lost. */
void
smlm_zephyr_microphone_missed(void)
{
	if (listener == NULL)
		return;
	smlm_samples_missed(listener, 1);
	smlm_zephyr_doorbell_ring();
}

const smlm_samples_source_t smlm_zephyr_microphone_source = {
	.settling_runs = SMLM_ZEPHYR_MICROPHONE_SETTLING,
	.least_decibels = SMLM_ZEPHYR_MICROPHONE_LEAST,
	.greatest_factor = SMLM_ZEPHYR_MICROPHONE_FACTOR,
	.most_hiss = SMLM_ZEPHYR_MICROPHONE_HISS, .open = microphone_open,
	.start = microphone_start, .stop = microphone_stop,
	.lock = smlm_zephyr_microphone_lock, .unlock = smlm_zephyr_microphone_unlock };
