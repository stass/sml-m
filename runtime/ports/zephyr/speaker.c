/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The speaker of a board (speaker.h) under the one driver of sound (samples.h), over an I2S
 * transmitter that plays memory by DMA (smlm_zephyr.h).
 *
 * This is where the loudspeaker is protected, and the one place.  A program can send any
 * level, so each is held to the greatest that the board states as it is written in the form
 * that goes out, and nothing else comes to the transmitter.  A level below that is played as
 * it is.
 */

#include "smlm_zephyr.h"
#include "speaker.h"

static_assert(SMLM_ZEPHYR_SPEAKER_MOST > 0 && SMLM_ZEPHYR_SPEAKER_MOST <= INT16_MAX,
    "the greatest level is one");
static_assert(sizeof(smlm_samples_run_t) == SMLM_ZEPHYR_I2S_RUN_BYTES &&
    SMLM_SAMPLES_RUNS == SMLM_ZEPHYR_I2S_RUNS && SMLM_SAMPLES_A_SECOND == 16000,
    "the transmitter plays the driver's runs");

static struct {
	smlm_samples_output_t	*output;	/* of the runs that the hardware has, or null */
	uint64_t		 since;		/* when it was last given one or told of one */
} speaker;

smlm_ready_t smlm_zephyr_speaker_ready;

static void
speaker_open(smlm_samples_output_t *output)
{
	(void)output;
	smlm_zephyr_i2s_open(SMLM_ZEPHYR_SPEAKER_CLOCK, SMLM_ZEPHYR_SPEAKER_WORD,
	    SMLM_ZEPHYR_SPEAKER_DATA);
}

static bool
speaker_stopped(smlm_samples_output_t *output)
{
	(void)output;
	return (smlm_zephyr_i2s_stopped());
}

/* A level on both channels, no further from 0 than the loudspeaker may have. */
static uint32_t
frame_of(int32_t level)
{
	if (level > SMLM_ZEPHYR_SPEAKER_MOST)
		level = SMLM_ZEPHYR_SPEAKER_MOST;
	else if (level < -SMLM_ZEPHYR_SPEAKER_MOST)
		level = -SMLM_ZEPHYR_SPEAKER_MOST;
	return ((uint32_t)(uint16_t)level << 16 | (uint16_t)level);
}

/* The last level first, as the frames lie over the levels and are twice as long. */
static void
speaker_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	for (uint32_t i = SMLM_SAMPLES_RUN; i-- > 0;)
		run->frames[i] = frame_of(run->levels[i]);
	speaker.output = output;
	speaker.since = smlm_zephyr_now();
	smlm_zephyr_i2s_send(run->frames);
}

static void
speaker_stop(smlm_samples_output_t *output)
{
	(void)output;
	smlm_zephyr_i2s_stop();
	speaker.output = NULL;
}

const smlm_samples_port_t smlm_zephyr_speaker_port = {
	.silent_runs = SMLM_ZEPHYR_SPEAKER_SILENT_RUNS, .open = speaker_open,
	.stopped = speaker_stopped, .start = speaker_start, .stop = speaker_stop,
	.lock = smlm_zephyr_i2s_lock, .unlock = smlm_zephyr_i2s_unlock };

void
smlm_zephyr_i2s_sent(void)
{
	speaker.since = smlm_zephyr_now();
	smlm_samples_ended(speaker.output);
	smlm_zephyr_doorbell_ring();
}

bool
smlm_zephyr_speaker_stands(void)
{
	enum { RUN_STANDS_MS = 1000 };
	const uint32_t before = smlm_zephyr_i2s_lock();
	const bool stands = speaker.output != NULL && smlm_zephyr_now() - speaker.since >=
	    (uint64_t)smlm_zephyr_tick_hz * RUN_STANDS_MS / 1000;

	smlm_zephyr_i2s_unlock(before);
	return (stands);
}

bool
smlm_zephyr_speaker_quiet(void)
{
	const uint32_t before = smlm_zephyr_i2s_lock();
	const bool quiet = speaker.output == NULL;

	smlm_zephyr_i2s_unlock(before);
	return (quiet);
}
