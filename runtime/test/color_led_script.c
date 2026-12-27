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
script_store(const smlm_color_led_generator_t *generator, uint32_t place,
    uint32_t wire)
{
	smlm_color_led_script_t *const s = &smlm_color_led_script;

	(void)generator;
	s->stores++;
	if (s->out != NULL || place >= SMLM_COLOR_LED_SCRIPT_PIXELS)
		s->forbidden++;
	else
		s->frame[place] = wire;
}

static void
script_off(const smlm_color_led_generator_t *generator)
{
	smlm_color_led_script_t *const s = &smlm_color_led_script;

	(void)generator;
	s->offs++;
	if (s->out != NULL)
		s->forbidden++;
	else
		memset(s->frame, 0, sizeof(s->frame));
}

static void
script_start(smlm_color_led_generator_t *generator, uint32_t bytes)
{
	smlm_color_led_script_t *const s = &smlm_color_led_script;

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
script_darken(smlm_color_led_generator_t *generator, uint32_t bytes)
{
	script_start(generator, bytes);
	return (true);
}

const smlm_color_led_functions_t smlm_rp2040_generator_functions = {
	.store = script_store, .off = script_off,
	.start = script_start, .darken = script_darken,
};

void
smlm_color_led_ring(void)
{
	smlm_color_led_script.rings++;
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
