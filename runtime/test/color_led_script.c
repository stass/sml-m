/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The scripted port of color LEDs: color_led_script.h. */

#include <string.h>

#include "color_led_script.h"

smlm_color_led_script_t smlm_color_led_script;

static void
script_store(const smlm_color_led_generator_t *generator, void *place,
    uint32_t pixel, uint32_t wire)
{
	smlm_color_led_script_t *const s = &smlm_color_led_script;

	(void)generator;
	s->place = place;
	s->stores++;
	if (s->out != NULL || pixel >= SMLM_COLOR_LED_SCRIPT_PIXELS)
		s->forbidden++;
	else
		s->frame[pixel] = wire;
}

static void
script_off(const smlm_color_led_generator_t *generator, void *place)
{
	smlm_color_led_script_t *const s = &smlm_color_led_script;

	(void)generator;
	s->place = place;
	s->offs++;
	if (s->out != NULL)
		s->forbidden++;
	else
		memset(s->frame, 0, sizeof(s->frame));
}

static void
script_start(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	smlm_color_led_script_t *const s = &smlm_color_led_script;

	s->place = place;
	s->starts++;
	if (s->out != NULL || generator->pixels > SMLM_COLOR_LED_SCRIPT_PIXELS)
		s->forbidden++;
	s->out = generator;
	s->pin = generator->pin;
	s->pixels = generator->pixels;
	s->bytes = bytes;
	memcpy(s->sent, s->frame, sizeof(s->sent));
	smlm_pin_drive(generator->pin, false);
}

static bool
script_darken(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	script_start(generator, place, bytes);
	return (true);
}

const smlm_color_led_functions_t smlm_rp2_generator_functions = {
	.store = script_store, .off = script_off,
	.start = script_start, .darken = script_darken,
};

void
smlm_color_led_ring(void)
{
	smlm_color_led_script.rings++;
	if (smlm_color_led_script.rung != NULL)
		smlm_color_led_script.rung();
}

bool
smlm_color_led_script_end(void)
{
	smlm_color_led_generator_t *const out = smlm_color_led_script.out;

	if (out == NULL)
		return (false);
	smlm_color_led_script.out = NULL;
	smlm_color_led_ended(out);
	return (true);
}
