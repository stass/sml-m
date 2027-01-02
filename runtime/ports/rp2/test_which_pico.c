/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The look at the start that tells a Pico from a Pico W (which_pico.c), over the
 * pins and the converter of either board, as their schematics have them: each at
 * both ends of its pad's pull-up and of its supply, a Pico without one too.  Each
 * is told right, once the divider has settled; the look leaves GPIO 25 and 29 and
 * the converter alone; and a Pico W's wireless chip has its power pin driven low.
 * The seeds leave out the pull-up, and the step that gives that pin to the
 * processor.
 */

#include <stdio.h>

#include "analog.h"
#include "board.h"
#include "pins.h"
#include "rp2.h"
#include "which_pico.h"

enum { POWER = 23, SELECT = 25, SENSE = 29, GPIOS = 30, SETTLED_US = 700 };

typedef struct look {
	bool		is_pico_w;
	uint32_t	supply_mv;
	uint32_t	pull_kohm;
} look_t;

/* The board that is looked at, and what has been done to it. */
static look_t board;
static bool taken[GPIOS], driven[GPIOS], high[GPIOS];
static bool converter_on, pulled_up;
static uint64_t now, changed;

/* What the look may never do, said once each time that it does. */
static bool wrong;

static void
need(bool holds, const char *what)
{
	if (holds)
		return;
	printf("%s\n", what);
	wrong = true;
}

uint64_t
smlm_rp2_now_us(void)
{
	return (now++);
}

void
smlm_pin_release(uint32_t pin)
{
	taken[pin] = true;
	driven[pin] = false;
	changed = now;
}

void
smlm_pin_drive(uint32_t pin, bool level)
{
	need(taken[pin], "a pin is driven that is not the processor's");
	driven[pin] = true;
	high[pin] = level;
	changed = now;
}

void
smlm_analog_claim(uint32_t input)
{
	need(input == SENSE - 26, "another input is claimed");
	converter_on = true;
	pulled_up = false;
	changed = now;
}

void
smlm_rp2_analog_pull_up(uint32_t input)
{
	need(input == SENSE - 26, "another input is pulled up");
	pulled_up = true;
	changed = now;
}

void
smlm_rp2_analog_off(void)
{
	converter_on = false;
}

/*
 * The count at GPIO 29: on a Pico the divider, a third of the supply behind 200 / 3
 * kilohms, and on a Pico W 10 kilohms to ground; and the pull-up to 3.3 V.
 */
uint32_t
smlm_analog_count(uint32_t input, smlm_analog_scale_t scale)
{
	const double behind = board.is_pico_w ? 10 : 200.0 / 3;
	const double open = board.is_pico_w ? 0 : board.supply_mv / 3.0;
	double mv = open;

	(void)scale;
	need(input == SENSE - 26 && converter_on, "no conversion");
	need(driven[SELECT] && !high[SELECT], "GPIO 25 is not low");
	need(now >= changed + SETTLED_US, "the divider has not settled");
	if (pulled_up)
		mv += (3300 - open) * behind / (behind + board.pull_kohm);
	return ((uint32_t)(mv * 4095 / 3300));
}

static void
look_at(look_t look)
{
	bool said;

	board = look;
	for (uint32_t pin = 0; pin < GPIOS; pin++)
		taken[pin] = driven[pin] = high[pin] = false;
	converter_on = pulled_up = false;
	said = smlm_rp2040_is_pico_w();
	need(said == look.is_pico_w, look.is_pico_w ?
	    "a Pico W is taken for a Pico" : "a Pico is taken for a Pico W");
	need(!driven[SELECT] && !driven[SENSE] && !converter_on,
	    "the look leaves something on");
	need(driven[POWER] == look.is_pico_w && !high[POWER],
	    "the wireless chip's power is not as it should be");
}

int
main(void)
{
	static const uint32_t supplies[] = { 0, 1800, 5000, 5500 };

	for (uint32_t i = 0; i < sizeof(supplies) / sizeof(supplies[0]); i++)
		for (uint32_t pull = 50; pull <= 80; pull += 30) {
			look_at((look_t){ true, supplies[i], pull });
			look_at((look_t){ false, supplies[i], pull });
		}
	return (wrong);
}
