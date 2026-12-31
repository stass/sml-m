/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A strip of color LEDs: strip.h.
 *
 * Seeded faults: SMLM_PAGE_SEED_RED_FIRST takes every LED for one whose bytes are red,
 * green and blue, and SMLM_PAGE_SEED_ONE_SHORT lays a strip without its last LED.
 */

#include "color_led.h"
#include "strip.h"

enum { BYTE_NS = 8 * (SMLM_COLOR_LED_ONE_HIGH_NS + SMLM_COLOR_LED_ONE_LOW_NS) };
static_assert(SMLM_COLOR_LED_ONE_HIGH_NS + SMLM_COLOR_LED_ONE_LOW_NS ==
    SMLM_COLOR_LED_ZERO_HIGH_NS + SMLM_COLOR_LED_ZERO_LOW_NS,
    "a byte is as long whatever it says");

/* An LED's bytes in the order in which it takes them, a letter for the color of each. */
static const char *
letters_of(uint32_t order)
{
	static const char *const letters[] = {
		[SMLM_KINDS_WORD_ColorLed_strip_order_rbg] = "rbg",
		[SMLM_KINDS_WORD_ColorLed_strip_order_gbr] = "gbr",
		[SMLM_KINDS_WORD_ColorLed_strip_order_brg] = "brg",
		[SMLM_KINDS_WORD_ColorLed_strip_order_bgr] = "bgr",
		[SMLM_KINDS_WORD_ColorLed_strip_order_rgb] = "rgb",
		[SMLM_KINDS_WORD_ColorLed_strip_order_default] = "",
		[SMLM_KINDS_WORD_ColorLed_strip_order_grb] = "grb",
		[SMLM_KINDS_WORD_ColorLed_strip_order_grbw] = "grbw",
		[SMLM_KINDS_WORD_ColorLed_strip_order_rgbw] = "rgbw",
	};
	static_assert(sizeof(letters) / sizeof(letters[0]) ==
	    SMLM_KINDS_GREATEST_ColorLed_strip_order + 1, "every word");

#ifdef SMLM_PAGE_SEED_RED_FIRST
	order = SMLM_KINDS_WORD_ColorLed_strip_order_rgb;
#endif
	return (letters[order]);
}

static uint8_t
with_white(uint32_t part, uint32_t white)
{
	return ((uint8_t)(part + white < UINT8_MAX ? part + white : UINT8_MAX));
}

/* The LED of that number shows what it has. */
static void
latch(smlm_page_strip_t *strip, uint32_t led)
{
	const uint8_t *const held = &strip->held[led * strip->led_bytes];
	uint8_t *const shown = &strip->shown[led * SMLM_PAGE_COLOR_BYTES];
	uint32_t red = 0, green = 0, blue = 0, white = 0;

	for (uint32_t i = 0; i < strip->led_bytes; i++) {
		switch (strip->letters[i]) {
		case 'r':
			red = held[i];
			break;
		case 'g':
			green = held[i];
			break;
		case 'b':
			blue = held[i];
			break;
		default:
			white = held[i];
			break;
		}
	}
	shown[0] = with_white(red, white);
	shown[1] = with_white(green, white);
	shown[2] = with_white(blue, white);
}

uint64_t
smlm_page_strip_shows_at(const smlm_page_strip_t *strip)
{
	return (strip->rests_from + SMLM_COLOR_LED_LATCH_NS);
}

/* What the line has come to at this time: if it has rested, the LEDs show. */
static void
rest_until(smlm_page_strip_t *strip, uint64_t now)
{
	if (strip->taken == 0 || now < smlm_page_strip_shows_at(strip))
		return;
	for (uint32_t led = 0; led < strip->leds; led++)
		latch(strip, led);
	strip->taken = 0;
}

void
smlm_page_strip_lay(smlm_page_strip_t *strip, uint32_t leds, uint32_t order)
{
	__builtin_memset(strip, 0, sizeof(*strip));
#ifdef SMLM_PAGE_SEED_ONE_SHORT
	leds--;
#endif
	strip->leds = leds;
	strip->letters = letters_of(order);
	while (strip->letters[strip->led_bytes] != '\0')
		strip->led_bytes++;
}

void
smlm_page_strip_byte(smlm_page_strip_t *strip, uint8_t byte, uint64_t now)
{
	rest_until(strip, now);
	if (strip->taken < strip->leds * strip->led_bytes)
		strip->held[strip->taken++] = byte;
	strip->rests_from = (now > strip->rests_from ? now : strip->rests_from) +
	    BYTE_NS;
}

const uint8_t *
smlm_page_strip_colors(smlm_page_strip_t *strip, uint64_t now)
{
	rest_until(strip, now);
	return (strip->shown);
}
