/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The test firmware of both kinds of color LEDs on the Interstate 75 W, each through the
 * driver that programs use, with no engine and no host: the panel as a strip of 2,048
 * pixels whose wires go by the order "rbg", and the board's own color LED.
 *
 * A bar of two columns goes across the panel, two columns further with each frame, some
 * thirty frames a second.  Its upper third is red, its middle green and its lower blue.
 * The color LED is dim green while the frames come, and red once the panel's list has
 * stood still, after which the panel is dark.  At the run deadline both go dark, and the
 * board comes back to its loader.
 *
 * Little light: at most four LEDs of a pair of rows are lit at once, at a quarter of the
 * brightness.
 */

#include "color_led.h"
#include "generator.h"
#include "panel.h"

const uint64_t smlm_rp2_run_deadline_us = SMLM_RP2_RUN_DEADLINE_US;

enum {
	PANEL_PAD = SMLM_PANEL_DARK,
	LED_PAD = 18,
	BRIGHT = 0x40,
	FRAME_US = 33333,
	/* Between two looks, longer than a refresh. */
	LOOK_US = 100000,
};

SMLM_RP2350_OWN_PANEL(panel);
SMLM_RP2_GENERATOR(led, 0, 1);
enum { PANEL, LED };
static const smlm_device_t table[] = {
	SMLM_HUB75_ENTRY(PANEL, "HUB75", PANEL_PAD, panel)
	SMLM_COLOR_LED_ENTRY(LED, "LED", LED_PAD, led,
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb,
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb,
	    SMLM_KINDS_WORD_ColorLed_strip_order_grb)
};

/* The place that an engine would reserve for the color LED; the panel has none. */
alignas(smlm_rp2_place_t) static unsigned char led_place[
    sizeof(smlm_rp2_place_t) + sizeof(uint32_t)];

/* What the functions of a device are handed. */
static void *
handed(uint32_t device)
{
	return (device == LED ? led_place : table[device].state);
}

static void
configure(uint32_t device, uint32_t order, uint32_t pixels)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = order,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = pixels,
	};

	smlm_color_led_configure(table[device].state, NULL,
	    device == LED ? led_place : NULL, parameters, NULL,
	    SMLM_KINDS_END_ColorLed_strip_off);
}

/* An operation of a strip.  The stack bound knows what this one function calls. */
[[gnu::noinline]] static uint32_t
call_strip(uint32_t device, uint32_t operation, uint32_t first, uint32_t second)
{
	return ((uint32_t)smlm_color_led_calls[operation](handed(device), first,
	    second, 0));
}

/* Whether the frame was the program's; one that is not is left as it is. */
static bool
set(uint32_t device, uint32_t pixel, uint32_t color)
{
	return (call_strip(device, SMLM_KINDS_OPERATION_ColorLed_strip_set, pixel,
	    color) == 0);
}

static bool
show(uint32_t device)
{
	return (call_strip(device, SMLM_KINDS_OPERATION_ColorLed_strip_show, 0,
	    0) == 0);
}

/* The bar at column, in its colors or dark. */
static bool
draw_bar(uint32_t column, bool lit)
{
	bool drawn = true;

	for (uint32_t row = 0; row < SMLM_HUB75_ROWS; row++) {
		const uint32_t color = !lit ? 0 :
		    (uint32_t)BRIGHT << (16 - 8 * (3 * row / SMLM_HUB75_ROWS));
		const uint32_t place = row * SMLM_HUB75_COLUMNS + column;

		drawn = set(PANEL, place, color) && set(PANEL, place + 1, color) &&
		    drawn;
	}
	return (drawn);
}

/* The next frame, unless the last one is still on its way. */
static void
move_bar(void)
{
	static uint32_t column;
	const uint32_t next = (column + 2) % SMLM_HUB75_COLUMNS;

	if (!draw_bar(column, false))
		return;
	(void)draw_bar(next, true);
	(void)show(PANEL);
	column = next;
}

static void
light_led(uint32_t color)
{
	while (!set(LED, 0, color) || !show(LED))
		smlm_rp2_feed();
}

void
smlm_rp2_main(void)
{
	uint64_t frame = 0, look = 0;
	uint64_t now;
	bool stalled = false;

	configure(PANEL, SMLM_KINDS_WORD_ColorLed_strip_order_rbg,
	    SMLM_HUB75_PIXELS);
	configure(LED, SMLM_KINDS_WORD_ColorLed_strip_order_grb, 1);
	light_led(BRIGHT / 4 << 8);
	while ((now = smlm_rp2_now_us()) < smlm_rp2_run_deadline_us) {
		smlm_rp2_feed();
		if (stalled)
			continue;
		if (now - frame >= FRAME_US) {
			frame = now;
			move_bar();
		}
		if (now - look < LOOK_US)
			continue;
		look = now;
		if (!smlm_hub75_look(&panel_panel)) {
			stalled = true;
			smlm_hub75_dark();
			light_led(BRIGHT / 4 << 16);
		}
	}
	smlm_color_led_reset(handed(PANEL), SMLM_KINDS_END_ColorLed_strip_off);
	smlm_color_led_reset(handed(LED), SMLM_KINDS_END_ColorLed_strip_off);
	/* Nobody looks any more, so not once the frame on its way has ended. */
	smlm_hub75_dark();
}
