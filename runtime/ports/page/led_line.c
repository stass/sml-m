/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The data line of a strip of color LEDs: led_line.h.  It has the functions of the
 * generator that the rows of the board's own table name (ports/rp2/generator.h).
 *
 * Seeded fault: SMLM_PAGE_SEED_NO_LATCH tells the driver of a frame's end with its last
 * bit, before the line has rested.
 */

#include "board.h"
#include "led_line.h"
#include "page_time.h"
#include "smlmicro.h"
#include "strip.h"

enum { NS_PER_US = 1000 };

static_assert(SMLM_RP2_STRIP_PIXELS == SMLM_PAGE_STRIP_LEDS,
    "a page tells of as many LEDs as the longest strip of a board has");

static struct {
	smlm_page_strip_t		 strip;		/* of no LEDs: none yet */
	smlm_color_led_generator_t	*sending;	/* or null */
	uint64_t			 due;		/* then: microseconds */
} line;

static void
line_store([[maybe_unused]] const smlm_color_led_generator_t *generator, void *place,
    uint32_t pixel, uint32_t wire)
{
	smlm_rp2_place_t *const to = place;

	to->pixels[pixel] = wire;
}

static void
line_off(const smlm_color_led_generator_t *generator, void *place)
{
	smlm_rp2_place_t *const to = place;

	for (uint32_t i = 0; i < generator->pixels; i++)
		to->pixels[i] = 0;
}

/* The whole frame goes to the strip at once, which knows how long each byte takes. */
static void
line_start(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	const smlm_rp2_place_t *const from = place;
	const uint64_t now = smlm_page_now() * NS_PER_US;
	uint64_t end;

	if (line.strip.leds == 0)
		smlm_page_strip_lay(&line.strip, generator->pixels, generator->order);
	smlm_pin_drive(generator->pin, false);
	for (uint32_t i = 0; i < generator->pixels; i++)
		for (uint32_t byte = 0; byte < bytes; byte++)
			smlm_page_strip_byte(&line.strip,
			    (uint8_t)(from->pixels[i] >> (24 - 8 * byte)), now);
	end = smlm_page_strip_shows_at(&line.strip);
#ifdef SMLM_PAGE_SEED_NO_LATCH
	end -= SMLM_COLOR_LED_LATCH_NS;
#endif
	line.sending = generator;
	line.due = (end + NS_PER_US - 1) / NS_PER_US;
}

/* The LEDs keep their colors, so they are sent the frame. */
static bool
line_darken(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	line_start(generator, place, bytes);
	return (true);
}

const smlm_color_led_functions_t smlm_rp2_generator_functions = {
	.store = line_store, .off = line_off,
	.start = line_start, .darken = line_darken,
};

/* The driver is told between two runs, so nobody has to be woken for it. */
void
smlm_color_led_ring(void)
{
}

uint64_t
smlm_page_led_line_due(void)
{
	return (line.sending != NULL ? line.due : SMLM_NEVER);
}

void
smlm_page_led_line_serve(uint64_t now)
{
	smlm_color_led_generator_t *const sent = line.sending;

	if (sent == NULL || now < line.due)
		return;
	/* The driver may start the next frame from here. */
	line.sending = NULL;
	smlm_color_led_ended(sent);
}

void
smlm_page_led_line_end(void)
{
	/* The frame that was out, and then the reset's own. */
	while (line.sending != NULL)
		smlm_page_led_line_serve(line.due);
	line.strip.leds = 0;
}

const uint8_t *
smlm_page_led_line_colors(uint64_t now)
{
	return (smlm_page_strip_colors(&line.strip, now * NS_PER_US));
}
