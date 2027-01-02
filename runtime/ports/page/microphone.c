/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The microphone of a drawn board: microphone.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_CLAP_LASTS has a clap go on; SMLM_PAGE_SEED_VOICE_GOES_ON
 * begins a recording where the voice of the one before it was.
 */

#include "greeting.h"
#include "microphone.h"
#include "page_time.h"

enum {
	RUN_US = 1000000 / (SMLM_SAMPLES_HEARD_A_SECOND / SMLM_SAMPLES_HEARD_RUN),
	/* A page that gets no turn for so many runs has missed them. */
	LATE_RUNS = 64,
	/* How far a level of noise goes to either side: some 30 decibels, and 87. */
	QUIET = 15,
	CLAP = 16000,
	CLAP_RUNS = 12		/* each half as loud as the one before */
};
static_assert(SMLM_PAGE_GREETING_A_SECOND == SMLM_SAMPLES_HEARD_A_SECOND);

smlm_ready_t smlm_page_microphone_ready;

static struct {
	smlm_samples_input_t	*input;		/* that it hears for, or null while it is off */
	uint64_t		ends_at;	/* when its run is full: microseconds */
	uint32_t		run;
	uint32_t		clap;		/* runs of a clap that are still to come */
	uint32_t		chance;
	smlm_page_greeting_t	voice;
} hearing;

static void
microphone_off(smlm_samples_input_t *input)
{
	(void)input;
	hearing.input = NULL;
}

/* The voice that speaks in a recording says its first word next. */
static void
begin_voice(void)
{
#ifndef SMLM_PAGE_SEED_VOICE_GOES_ON
	hearing.voice = (smlm_page_greeting_t){ .sample = 0 };
#endif
}

static void
microphone_on(smlm_samples_input_t *input)
{
	hearing.input = input;
	hearing.run = 0;
	hearing.clap = 0;
	begin_voice();
	hearing.ends_at = smlm_page_now() + RUN_US;
}

static uint32_t
microphone_lock(void)
{
	return (0);
}

static void
microphone_unlock(uint32_t before)
{
	(void)before;
}

const smlm_samples_source_t smlm_page_microphone = {
	.settling_runs = 1, .least_decibels = 8, .greatest_factor = 4, .open = microphone_off,
	.start = microphone_on, .stop = microphone_off, .lock = microphone_lock,
	.unlock = microphone_unlock
};

static int32_t
noise(int32_t most)
{
	hearing.chance = hearing.chance * 1664525 + 1013904223;
	return ((int32_t)(hearing.chance >> 16) % (2 * most + 1) - most);
}

/* What is in the room for the time of a run. */
static void
hear(int16_t levels[SMLM_SAMPLES_HEARD_RUN], bool records)
{
	const int32_t most = hearing.clap == 0 ? QUIET :
	    QUIET + (CLAP >> (CLAP_RUNS - hearing.clap));

	if (!records)
		begin_voice();
	for (uint32_t i = 0; i < SMLM_SAMPLES_HEARD_RUN; i++)
		levels[i] = (int16_t)(noise(most) +
		    (records ? smlm_page_greeting_next(&hearing.voice) : 0));
#ifndef SMLM_PAGE_SEED_CLAP_LASTS
	if (hearing.clap > 0)
		hearing.clap--;
#endif
}

static void
serve(uint64_t now)
{
	if (hearing.input != NULL && hearing.ends_at + LATE_RUNS * RUN_US <= now) {
		const uint64_t missed = (now - hearing.ends_at) / RUN_US;

		hearing.ends_at += missed * RUN_US;
		smlm_samples_missed(hearing.input, missed < UINT32_MAX ?
		    (uint32_t)missed : UINT32_MAX);
	}
	while (hearing.input != NULL && hearing.ends_at <= now) {
		int16_t *const levels = hearing.input->runs[hearing.run];

		hear(levels, hearing.input->left > 0);
		hearing.ends_at += RUN_US;
		hearing.run = (hearing.run + 1) % SMLM_SAMPLES_HEARD_RUNS;
		smlm_samples_heard(hearing.input, levels);
	}
}

static uint64_t
due(void)
{
	return (hearing.input == NULL ? SMLM_NEVER : hearing.ends_at);
}

static void
end(void)
{
	hearing.input = NULL;
	hearing.clap = 0;
	hearing.chance = 0;
}

const smlm_page_clockwork_t smlm_page_microphone_clockwork = {
	.serve = serve, .due = due, .end = end
};

void
smlm_page_microphone_clap(void)
{
	if (hearing.input != NULL)
		hearing.clap = CLAP_RUNS;
}

bool
smlm_page_microphone_listens(void)
{
	return (hearing.input != NULL);
}
