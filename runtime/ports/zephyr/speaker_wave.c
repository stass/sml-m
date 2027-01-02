/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The player of a loudspeaker on a pad (speaker.h), over a unit that makes waves and takes
 * the high time of each period from a list (smlm_zephyr.h).  The loudspeaker follows the
 * mean of the periods: so a level is the share of a period for which the pad is high, and
 * the lowest is none of it.  The board's board.h states the pad and the unit.
 *
 * No level is held back.  A board whose loudspeaker one of them could harm needs the word
 * of it here first.
 */

#include "smlm_zephyr.h"
#include "speaker.h"

/* Two periods a sample, at a pace that is above hearing. */
static_assert(SMLM_SAMPLES_RUN == SMLM_ZEPHYR_LIST_VALUES &&
    SMLM_SAMPLES_RUNS == SMLM_ZEPHYR_LISTS &&
    SMLM_SAMPLES_A_SECOND == SMLM_ZEPHYR_LIST_VALUES_A_SECOND &&
    sizeof(int16_t) == sizeof(uint16_t), "the unit plays the driver's runs");
static_assert(SMLM_ZEPHYR_SPEAKER_REST == INT16_MIN, "the pad rests low");

void
smlm_zephyr_player_open(void)
{
	smlm_zephyr_list_open(SMLM_ZEPHYR_SPEAKER_PAD);
}

bool
smlm_zephyr_player_stopped(void)
{
	return (smlm_zephyr_list_stopped());
}

/* The unit's word for a level: the counts of a period for which the pad is high, first. */
static uint16_t
value_of(int32_t level)
{
	return ((uint16_t)(SMLM_ZEPHYR_LIST_HIGH_FIRST |
	    (uint32_t)(level - INT16_MIN) * SMLM_ZEPHYR_LIST_COUNTS >> 16));
}

/* The values lie over the levels, each in the two bytes of its own. */
void
smlm_zephyr_player_send(smlm_samples_run_t *run, uint32_t which)
{
	for (uint32_t i = 0; i < SMLM_SAMPLES_RUN; i++)
		run->levels[i] = (int16_t)value_of(run->levels[i]);
	smlm_zephyr_list_send(which, (const uint16_t *)run->levels);
}

void
smlm_zephyr_player_stop(void)
{
	smlm_zephyr_list_stop();
}

uint32_t
smlm_zephyr_player_lock(void)
{
	return (smlm_zephyr_list_lock());
}

void
smlm_zephyr_player_unlock(uint32_t before)
{
	smlm_zephyr_list_unlock(before);
}

void
smlm_zephyr_list_sent(void)
{
	smlm_zephyr_speaker_sent();
}
