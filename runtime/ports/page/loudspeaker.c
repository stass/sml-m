/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The loudspeaker of a drawn board: loudspeaker.h.
 *
 * Seeded fault: SMLM_PAGE_SEED_RUN_TWICE plays each run twice.
 */

#include "loudspeaker.h"
#include "page_time.h"

enum { RUN_US = 1000000 / (SMLM_SAMPLES_A_SECOND / SMLM_SAMPLES_RUN) };

smlm_ready_t smlm_page_loudspeaker_ready;

static struct {
	smlm_samples_output_t	*output;	/* that it plays for, or null at rest */
	smlm_samples_run_t	*runs[SMLM_SAMPLES_RUNS];	/* the first is playing */
	uint32_t		count;
	uint64_t		ends_at;	/* when that one ends: microseconds */
	bool			is_serving;	/* what is started now follows what has ended */
	uint32_t		played;
	int16_t			levels[SMLM_PAGE_LOUDSPEAKER_LEVELS];
} playing;
static_assert(SMLM_PAGE_LOUDSPEAKER_LEVELS % SMLM_SAMPLES_RUN == 0);

static void
speaker_rest(smlm_samples_output_t *output)
{
	(void)output;
	playing.output = NULL;
	playing.count = 0;
}

static bool
speaker_stopped(smlm_samples_output_t *output)
{
	(void)output;
	return (playing.count == 0);
}

static void
speaker_start(smlm_samples_output_t *output, smlm_samples_run_t *run)
{
	if (playing.count == 0 && !playing.is_serving)
		playing.ends_at = smlm_page_now() + RUN_US;
	playing.output = output;
	playing.runs[playing.count++] = run;
}

static uint32_t
speaker_lock(void)
{
	return (0);
}

static void
speaker_unlock(uint32_t before)
{
	(void)before;
}

const smlm_samples_port_t smlm_page_loudspeaker = {
	.rest = 0, .silent_runs = 0, .open = speaker_rest, .stopped = speaker_stopped,
	.start = speaker_start, .stop = speaker_rest, .lock = speaker_lock,
	.unlock = speaker_unlock
};

static void
keep(const smlm_samples_run_t *run)
{
	if (playing.played + SMLM_SAMPLES_RUN > SMLM_PAGE_LOUDSPEAKER_LEVELS)
		return;
	__builtin_memcpy(&playing.levels[playing.played], run->levels, sizeof(run->levels));
	playing.played += SMLM_SAMPLES_RUN;
}

static void
serve(uint64_t now)
{
	playing.is_serving = true;
	while (playing.count > 0 && playing.ends_at <= now) {
		keep(playing.runs[0]);
#ifdef SMLM_PAGE_SEED_RUN_TWICE
		keep(playing.runs[0]);
#endif
		playing.runs[0] = playing.runs[1];
		playing.count--;
		playing.ends_at += RUN_US;
		smlm_samples_ended(playing.output);
	}
	playing.is_serving = false;
}

static uint64_t
due(void)
{
	return (playing.count == 0 ? SMLM_NEVER : playing.ends_at);
}

static void
end(void)
{
	speaker_rest(NULL);
	playing.played = 0;
}

const smlm_page_clockwork_t smlm_page_loudspeaker_clockwork = {
	.serve = serve, .due = due, .end = end
};

uint32_t
smlm_page_loudspeaker_take(const int16_t **levels)
{
	const uint32_t count = playing.played;

	*levels = playing.levels;
	playing.played = 0;
	return (count);
}
