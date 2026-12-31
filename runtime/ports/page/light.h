/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What is on an output pin, a light or a buzzer, from the wave that the program gives
 * the pin.  An eye sees how bright a light was as the share of a span of time in which
 * its pin was high; an ear hears how often in a second a buzzer's pin rises.  It has no
 * clock of its own.
 */

#ifndef SMLM_PAGE_LIGHT_H
#define	SMLM_PAGE_LIGHT_H

#include <stdbool.h>
#include <stdint.h>

/*
 * A wave, high at the start of each period, from the time that its first one begins.
 * A level is a wave that is high for all of its period or for none of it.  All is in
 * nanoseconds.
 */
typedef struct smlm_page_wave {
	uint64_t	rose;
	uint32_t	period;
	uint32_t	high;
} smlm_page_wave_t;

/* A light of null bytes is dark since time 0. */
typedef struct smlm_page_light {
	uint64_t		began;		/* the span: microseconds */
	uint64_t		counted;	/* to here, in the span: nanoseconds */
	uint64_t		lit;		/* before that, in the span: the same */
	smlm_page_wave_t	wave;
	smlm_page_wave_t	next;		/* a period of 0 for none */
} smlm_page_light_t;

/* A dark light, whose span begins now. */
smlm_page_light_t	smlm_page_light_from(uint64_t now);

/*
 * The pin gets this wave, high being at most period, from the end of the running
 * wave's period on, or at once in the place of a level.  The times now are in
 * microseconds.
 */
void	smlm_page_light_wave(smlm_page_light_t *light, uint32_t period,
	    uint32_t high, uint64_t now);

/* The pin has this level at once. */
void	smlm_page_light_set(smlm_page_light_t *light, bool high, uint64_t now);

/*
 * The share of the span that ends now, from 0 to 1, in which the pin was high; of a
 * span of no time, whether it is high.  The next span begins.
 */
double	smlm_page_light_share(smlm_page_light_t *light, uint64_t now);

/*
 * The pitch in hertz of a buzzer in the light's place, by the wave that the pin was
 * given last: 0, silence, for a level.
 */
double	smlm_page_light_pitch(const smlm_page_light_t *light);

#endif /* !SMLM_PAGE_LIGHT_H */
