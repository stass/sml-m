/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The player of a speaker behind an amplifier that takes I2S (speaker.h), over a
 * transmitter that plays memory by DMA (smlm_zephyr.h).  The board's board.h states the
 * three pads and the greatest level that the loudspeaker is ever given.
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

void
smlm_zephyr_player_open(void)
{
	smlm_zephyr_i2s_open(SMLM_ZEPHYR_SPEAKER_CLOCK, SMLM_ZEPHYR_SPEAKER_WORD,
	    SMLM_ZEPHYR_SPEAKER_DATA);
}

bool
smlm_zephyr_player_stopped(void)
{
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
void
smlm_zephyr_player_send(smlm_samples_run_t *run, uint32_t which)
{
	(void)which;
	for (uint32_t i = SMLM_SAMPLES_RUN; i-- > 0;)
		run->frames[i] = frame_of(run->levels[i]);
	smlm_zephyr_i2s_send(run->frames);
}

void
smlm_zephyr_player_stop(void)
{
	smlm_zephyr_i2s_stop();
}

uint32_t
smlm_zephyr_player_lock(void)
{
	return (smlm_zephyr_i2s_lock());
}

void
smlm_zephyr_player_unlock(uint32_t before)
{
	smlm_zephyr_i2s_unlock(before);
}

void
smlm_zephyr_i2s_sent(void)
{
	smlm_zephyr_speaker_sent();
}
