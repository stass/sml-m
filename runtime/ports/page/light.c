/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A light or a buzzer on an output pin: light.h.
 *
 * Seeded fault: SMLM_PAGE_SEED_WHOLE_PERIOD takes a wave's period for its high time.
 */

#include "light.h"

enum { NS_PER_US = 1000 };

static bool
is_level(const smlm_page_wave_t *wave)
{
	return (wave->high == 0 || wave->high == wave->period);
}

/* How long the wave was high from its first period on until now. */
static uint64_t
high_time(const smlm_page_wave_t *wave, uint64_t now)
{
	const uint64_t since = now - wave->rose;
	uint32_t high = wave->high;
	uint64_t part;

	/* The wave of null bytes has no period to divide by. */
	if (high == 0)
		return (0);
#ifdef SMLM_PAGE_SEED_WHOLE_PERIOD
	high = wave->period;
#endif
	part = since % wave->period;
	return (since / wave->period * high + (part < high ? part : high));
}

/* Counts what the wave that runs was high until now, a time in nanoseconds. */
static void
count_wave(smlm_page_light_t *light, uint64_t now)
{
	light->lit += high_time(&light->wave, now) -
	    high_time(&light->wave, light->counted);
	light->counted = now;
}

/* The same, with the next wave in its place from when it is due. */
static void
count_to(smlm_page_light_t *light, uint64_t now)
{
	if (light->next.period != 0 && light->next.rose <= now) {
		count_wave(light, light->next.rose);
		light->wave = light->next;
		light->next = (smlm_page_wave_t){ .period = 0 };
	}
	count_wave(light, now);
}

smlm_page_light_t
smlm_page_light_from(uint64_t now)
{
	return ((smlm_page_light_t){ .began = now,
	    .counted = now * NS_PER_US });
}

void
smlm_page_light_wave(smlm_page_light_t *light, uint32_t period, uint32_t high,
    uint64_t now)
{
	const smlm_page_wave_t *wave = &light->wave;
	const uint64_t at = now * NS_PER_US;
	uint64_t periods;

	count_to(light, at);
	light->next = (smlm_page_wave_t){ .period = 0 };
	if (is_level(wave)) {
		light->wave = (smlm_page_wave_t){ .rose = at, .period = period,
		    .high = high };
	} else if (period != wave->period || high != wave->high) {
		periods = (at - wave->rose + wave->period - 1) / wave->period;
		light->next = (smlm_page_wave_t){
			.rose = wave->rose + periods * wave->period,
			.period = period, .high = high };
	}
}

void
smlm_page_light_set(smlm_page_light_t *light, bool high, uint64_t now)
{
	const uint64_t at = now * NS_PER_US;

	count_to(light, at);
	light->next = (smlm_page_wave_t){ .period = 0 };
	light->wave = (smlm_page_wave_t){ .rose = at, .period = 1, .high = high };
}

double
smlm_page_light_share(smlm_page_light_t *light, uint64_t now)
{
	const uint64_t at = now * NS_PER_US, span = at - light->began * NS_PER_US;
	double share;

	count_to(light, at);
	if (span != 0)
		share = (double)light->lit / (double)span;
	else
		share = light->wave.high != 0 &&
		    (at - light->wave.rose) % light->wave.period < light->wave.high;
	light->began = now;
	light->lit = 0;
	return (share);
}

double
smlm_page_light_pitch(const smlm_page_light_t *light)
{
	const smlm_page_wave_t *last =
	    light->next.period != 0 ? &light->next : &light->wave;

	return (is_level(last) ? 0 : 1e9 / last->period);
}
