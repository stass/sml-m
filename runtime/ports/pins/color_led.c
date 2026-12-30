/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of color LEDs: color_led.h.
 *
 * A reset may meet a frame that is out, which only its report ends.  The report's
 * handler interrupts the thread and never the reverse, so it is enough that the
 * reset leaves its mark before it looks whether a frame is out: a report that comes
 * after the mark settles the reset, and one that comes before it has given the
 * frame back.  Nothing is masked, and no reset is lost.
 */

#include "color_led.h"

const uint8_t smlm_color_led_every_end[SMLM_KINDS_ENDS_ColorLed_strip] = {
	SMLM_KINDS_END_ColorLed_strip_hold, SMLM_KINDS_END_ColorLed_strip_off,
};

/* The generator of a strip by its place, which begins with its address. */
static smlm_color_led_generator_t *
generator_of(const void *place)
{
	return (*(smlm_color_led_generator_t *const *)place);
}

/* Whether a pixel has a white byte, its fourth. */
static bool
has_white(uint32_t order)
{
	return (order == SMLM_KINDS_WORD_ColorLed_strip_order_grbw ||
	    order == SMLM_KINDS_WORD_ColorLed_strip_order_rgbw);
}

/*
 * The bytes of a color as the order sends them, the first one highest, by the shift
 * of each: red, green and blue.
 */
static uint32_t
wire_of(uint32_t color, uint32_t order)
{
	static const uint8_t shifts[][3] = {
		[SMLM_KINDS_WORD_ColorLed_strip_order_rgb] = { 24, 16, 8 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_rbg] = { 24, 8, 16 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_grb] = { 16, 24, 8 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_gbr] = { 8, 24, 16 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_brg] = { 16, 8, 24 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_bgr] = { 8, 16, 24 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_grbw] = { 16, 24, 8 },
		[SMLM_KINDS_WORD_ColorLed_strip_order_rgbw] = { 24, 16, 8 },
	};
	static_assert(sizeof(shifts) / sizeof(shifts[0]) ==
	    SMLM_KINDS_GREATEST_ColorLed_strip_order + 1, "every word");
	const uint8_t *const shift = shifts[order];
	const uint32_t white = has_white(order) ? color >> 24 : 0;

	return ((color >> 16 & 0xff) << shift[0] |
	    (color >> 8 & 0xff) << shift[1] | (color & 0xff) << shift[2] | white);
}

/* The bytes of a pixel on the wire. */
static uint32_t
bytes_of(const smlm_color_led_generator_t *g)
{
	return (has_white(g->order) ? 4 : 3);
}

/*
 * Turns every pixel off and makes the strip dark, for a reset or for the
 * configuration.  Returns whether a frame is out for that; otherwise it is the
 * program's.
 */
static bool
darken(smlm_color_led_generator_t *g, void *place, bool reset)
{
	g->functions->off(g, place);
	g->dark = reset;
	atomic_store(&g->out, place);
	if (g->functions->darken(g, place, bytes_of(g)))
		return (true);
	atomic_store(&g->out, NULL);
	return (false);
}

/*
 * Says that the frame is the program's again, if it was refused meanwhile.  No
 * frame is out, so no handler comes between.  The doorbell rings in either case: the
 * generator is quiet, and a host that gave its engine up may wait for that.
 */
static void
tell(smlm_color_led_generator_t *g)
{
	if (atomic_load(&g->refused) != 0) {
		atomic_store(&g->refused, 0);
		smlm_device_ready(&g->ready);
	}
	smlm_color_led_ring();
}

/*
 * Notes a refusal, for the signal at the end of the frame.  The frame may have
 * ended since it was found out, before the note: then the signal is due now.
 */
static uint64_t
refuse(smlm_color_led_generator_t *g, uint32_t status)
{
	atomic_store(&g->refused, 1);
	if (atomic_load(&g->out) == NULL)
		tell(g);
	return (status);
}

/*
 * Carries out a reset that is due, with no frame out: the next holder finds the
 * frame off under either policy, and under off the strip is dark first.  One copy
 * serves its two callers, where memory for code is short.
 */
[[gnu::noinline]] static void
settle(smlm_color_led_generator_t *g, void *place)
{
	if (g->end == SMLM_KINDS_END_ColorLed_strip_off) {
		if (darken(g, place, true))
			return;
	} else {
		g->functions->off(g, place);
	}
	atomic_store(&g->ending, 0);
}

static uint64_t
strip_set(void *state, uint32_t index, uint32_t color, uint32_t third)
{
	smlm_color_led_generator_t *const g = generator_of(state);

	(void)third;
	if (atomic_load(&g->out) != NULL)
		return (refuse(g, SMLM_KINDS_ERROR_ColorLed_strip_set_Busy));
	if (index >= g->pixels)		/* one below 0 among them */
		return (SMLM_KINDS_ERROR_ColorLed_strip_set_Range);
	g->functions->store(g, state, index, wire_of(color, g->order));
	return (0);
}

static uint64_t
strip_show(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	smlm_color_led_generator_t *const g = generator_of(state);

	(void)first;
	(void)second;
	(void)third;
	if (atomic_load(&g->out) != NULL)
		return (refuse(g, SMLM_KINDS_ERROR_ColorLed_strip_show_Busy));
	g->dark = false;
	atomic_store(&g->out, state);
	g->functions->start(g, state, bytes_of(g));
	return (0);
}

static uint64_t
strip_length(void *state, uint32_t first, uint32_t second, uint32_t third)
{
	(void)first;
	(void)second;
	(void)third;
	return (generator_of(state)->pixels);
}

/*
 * The strip is made dark whatever its end policy: LEDs that kept their power
 * through a reset of the chip kept their light.
 */
void
smlm_color_led_configure(void *state, smlm_ready_t *ready, void *storage,
    const int64_t parameters[], const uint8_t strings[], uint32_t end)
{
	const smlm_color_led_strip_t *const strip = state;
	smlm_color_led_generator_t *const g = strip->generator;

	(void)ready;
	(void)strings;
	*(smlm_color_led_generator_t **)storage = g;
	g->pin = strip->pin;
	g->pixels = (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels];
	g->order = (uint32_t)
	    parameters[SMLM_KINDS_PARAMETER_ColorLed_strip_order];
	if (g->order == SMLM_KINDS_WORD_ColorLed_strip_order_default)
		g->order = strip->usual_order;
	g->end = end;
	(void)darken(g, storage, false);
}

void
smlm_color_led_reset(void *state, uint32_t end)
{
	smlm_color_led_generator_t *const g = generator_of(state);

	(void)end;
	atomic_store(&g->ending, 1);
	/* The report may have settled it between the two words. */
	if (atomic_load(&g->out) == NULL && atomic_load(&g->ending) != 0)
		settle(g, state);
}

void
smlm_color_led_ended(smlm_color_led_generator_t *g)
{
	void *const place = atomic_load(&g->out);

	if (place == NULL)
		return;
	/* A reset's own frame also settles one that came during it. */
	if (g->dark) {
		smlm_pin_release(g->pin);
		atomic_store(&g->ending, 0);
	}
	atomic_store(&g->out, NULL);
	if (atomic_load(&g->ending) != 0)
		settle(g, place);
	if (atomic_load(&g->out) == NULL)
		tell(g);
}

smlm_kinds_calls_ColorLed_strip_t smlm_color_led_calls = {
	[SMLM_KINDS_OPERATION_ColorLed_strip_length] = strip_length,
	[SMLM_KINDS_OPERATION_ColorLed_strip_set] = strip_set,
	[SMLM_KINDS_OPERATION_ColorLed_strip_show] = strip_show,
};
