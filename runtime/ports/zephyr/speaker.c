/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The speaker of a board (speaker.h) under the one driver of sound (samples.h), over the
 * board's player.  It keeps whose runs the player has, and since when.
 */

#include "smlm_zephyr.h"
#include "speaker.h"

static struct {
	smlm_samples_output_t	*output;	/* of the runs that the player has, or null */
	uint64_t		 since;		/* when it was last given one or told of one */
} speaker;

smlm_ready_t smlm_zephyr_speaker_ready;

static void
speaker_open(smlm_samples_output_t *output)
{
	(void)output;
	smlm_zephyr_player_open();
}

static bool
speaker_stopped(smlm_samples_output_t *output)
{
	(void)output;
	return (smlm_zephyr_player_stopped());
}

static void
speaker_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	speaker.output = output;
	speaker.since = smlm_zephyr_now();
	smlm_zephyr_player_send(run, (uint32_t)(run - output->runs));
}

static void
speaker_stop(smlm_samples_output_t *output)
{
	(void)output;
	smlm_zephyr_player_stop();
	speaker.output = NULL;
}

const smlm_samples_port_t smlm_zephyr_speaker_port = {
	.rest = SMLM_ZEPHYR_SPEAKER_REST,
	.silent_runs = SMLM_ZEPHYR_SPEAKER_SILENT_RUNS,
	.softer = SMLM_ZEPHYR_SPEAKER_SOFTER, .open = speaker_open,
	.stopped = speaker_stopped, .start = speaker_start, .stop = speaker_stop,
	.lock = smlm_zephyr_player_lock, .unlock = smlm_zephyr_player_unlock };

void
smlm_zephyr_speaker_sent(void)
{
	speaker.since = smlm_zephyr_now();
	smlm_samples_ended(speaker.output);
	smlm_zephyr_doorbell_ring();
}

bool
smlm_zephyr_speaker_stands(void)
{
	enum { RUN_STANDS_MS = 1000 };
	const uint32_t before = smlm_zephyr_player_lock();
	const bool stands = speaker.output != NULL && smlm_zephyr_now() - speaker.since >=
	    (uint64_t)smlm_zephyr_tick_hz * RUN_STANDS_MS / 1000;

	smlm_zephyr_player_unlock(before);
	return (stands);
}

bool
smlm_zephyr_speaker_quiet(void)
{
	const uint32_t before = smlm_zephyr_player_lock();
	const bool quiet = speaker.output == NULL;

	smlm_zephyr_player_unlock(before);
	return (quiet);
}
