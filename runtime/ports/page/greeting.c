/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A made-up voice: greeting.h.  The source and its resonances one behind the other are the
 * cascade of D. H. Klatt's "Software for a cascade/parallel formant synthesizer" (1980).
 */

#include <stdbool.h>

#include "greeting.h"

#define	PI	3.14159265358979323846
#define	RATE	((double)SMLM_PAGE_GREETING_A_SECOND)

enum { RESONANCES = 3 };

/*
 * The word: what the voice comes to at each moment, in thousandths of a second from its
 * beginning.  It goes from one to the next along a line.
 */
typedef struct sound {
	uint32_t	at;
	double		voice, breath;		/* how much of each */
	double		tones[RESONANCES];	/* hertz */
} sound_t;
static const sound_t word[] = {
	{   0,   0,   0, { 500, 1600, 2500 } },
	{  40,   0,   1, { 500, 1650, 2500 } },		/* h */
	{  90,  .2,  .8, { 530, 1700, 2500 } },
	{ 120,   1,   0, { 550, 1750, 2500 } },		/* e */
	{ 190,   1,   0, { 520, 1650, 2500 } },
	{ 230,  .6,   0, { 360, 1150, 2600 } },		/* l */
	{ 290,  .6,   0, { 360, 1050, 2600 } },
	{ 340,   1,   0, { 540,  900, 2450 } },		/* o */
	{ 450,   1,   0, { 520,  860, 2400 } },
	{ 560,  .6,   0, { 400,  800, 2300 } },		/* u */
	{ 640,   0,   0, { 380,  780, 2300 } }
};
static const double widths[RESONANCES] = { 70, 100, 140 };	/* hertz */

/* Each round has the word twice, with the throat's pitch in hertz as it begins and ends. */
#define	WORD_MS		640.0
#define	SECOND_AT_MS	840.0
enum { ROUND_MS = 1900 };
static const double pitches[2][2] = { { 110, 165 }, { 140, 90 } };

static double
between(double from, double to, double share)
{
	return (from + (to - from) * share);
}

/* The cosine of an angle from 0 to a third of a turn, to a hundred thousandth. */
static double
cosine(double angle)
{
	const double square = angle * angle;

	return (1 - square / 2 * (1 - square / 12 * (1 - square / 30 * (1 - square / 56))));
}

static double
resonance(double values[2], double tone, double width, double heard)
{
	const double fall = PI * width / RATE;
	const double decay = 1 - fall + fall * fall / 2;
	const double first = 2 * decay * cosine(2 * PI * tone / RATE);
	const double second = -decay * decay;
	const double value = (1 - first - second) * heard + first * values[0] +
	    second * values[1];

	values[1] = values[0];
	values[0] = value;
	return (value);
}

/* Noise from -1 to 1. */
static double
breath(uint32_t *chance)
{
	*chance = *chance * 1664525 + 1013904223;
	return ((double)(*chance >> 16) / 32768 - 1);
}

/* A pulse in each period of the throat, rounded off as one that opens and closes. */
static double
throat(smlm_page_greeting_t *g, double pitch)
{
	double pulse = 0;

	g->phase += pitch / RATE;
	if (g->phase >= 1) {
		g->phase -= 1;
		pulse = 1;
	}
	g->throat[0] += (pulse - g->throat[0]) / 8;
	g->throat[1] += (g->throat[0] - g->throat[1]) / 8;
	return (g->throat[1]);
}

/* What the mouth makes at a moment of the word. */
static double
said(smlm_page_greeting_t *g, double at, const double pitch[2])
{
	const sound_t *to = &word[1];
	double share, value;

	while (to->at <= at)
		to++;
	share = (at - to[-1].at) / (to->at - to[-1].at);
	value = between(to[-1].voice, to->voice, share) *
	    throat(g, between(pitch[0], pitch[1], at / WORD_MS)) * 60 +
	    between(to[-1].breath, to->breath, share) * breath(&g->chance) * .12;
	for (uint32_t i = 0; i < RESONANCES; i++)
		value = resonance(g->mouth[i],
		    between(to[-1].tones[i], to->tones[i], share), widths[i], value);
	return (value);
}

int32_t
smlm_page_greeting_next(smlm_page_greeting_t *g)
{
	const double at = g->sample * 1000 / RATE;
	const bool is_second = at >= SECOND_AT_MS;
	const double into = at - (is_second ? SECOND_AT_MS : 0);
	double value = 0, level;

	g->sample = (g->sample + 1) % (ROUND_MS * SMLM_PAGE_GREETING_A_SECOND / 1000);
	if (into < WORD_MS)
		value = said(g, into, pitches[is_second]);
	/* What leaves a mouth is how fast that changes. */
	level = (value - g->last) * 8000;
	g->last = value;
	return ((int32_t)(level > 12000 ? 12000 : level < -12000 ? -12000 : level));
}
