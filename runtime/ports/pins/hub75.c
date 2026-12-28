/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a HUB75 panel: hub75.h.
 *
 * While the columns of a pair of rows are shifted in, the LEDs show the pair that the
 * panel latched before it.  So in the time of a transfer's first pair they show the
 * last one of the transfer before, and must be lit as long as that one's plane asks.
 * A plane has its words once, for all of its places in the list, so all of these must
 * follow planes that are lit for the same time.
 */

#include <string.h>

#include "hub75.h"

enum {
	/* The color lines of a half. */
	COLORS = SMLM_HUB75_RED | SMLM_HUB75_GREEN | SMLM_HUB75_BLUE,

	/*
	 * The clocks of a row in which the LEDs are lit, from FIRST_LIT on: a
	 * multiple of four, for the two planes that are lit for less.  The LEDs are
	 * off for a while before the latch, which comes with the last column, and
	 * after the address has changed behind it.
	 */
	FIRST_LIT = 1,
	LIT = 60,
	LATCHED = SMLM_HUB75_COLUMNS - 1,
	WHOLE = 2,			/* the lowest plane that is lit for all LIT */
};
static_assert(LIT % (1 << WHOLE) == 0, "each plane's time in whole clocks");
static_assert(FIRST_LIT + LIT < LATCHED, "dark before the latch");

const uint8_t smlm_hub75_ends[1] = { SMLM_KINDS_END_ColorLed_strip_off };

/*
 * The plane of the transfer at place.  The two planes that are lit for less are each
 * followed by one that is sent once, and every other plane by one that is lit for
 * all LIT.  The planes that are sent more than once lie evenly between each other,
 * twice in the same order.
 */
static uint32_t
plane_at(uint32_t place)
{
	static const uint8_t once[SMLM_HUB75_ONCE] = { 1, 0, 2 };
	enum { REST = (SMLM_HUB75_TRANSFERS - SMLM_HUB75_ONCE) / 2 };

	if (place < SMLM_HUB75_ONCE)
		return (once[place]);
	return (SMLM_HUB75_PLANES - 1 -
	    (uint32_t)__builtin_ctz((place - SMLM_HUB75_ONCE) % REST + 1));
}

/*
 * How long the LEDs are lit while the columns of pair are shifted in.  Any place of
 * the plane tells what it follows.
 */
static uint32_t
lit_clocks(uint32_t plane, uint32_t pair)
{
	uint32_t latched = plane;	/* the plane that the LEDs show */
	uint32_t place = 0;

	if (pair == 0) {
		while (plane_at(place) != plane)
			place++;
		latched = plane_at((place + SMLM_HUB75_TRANSFERS - 1) %
		    SMLM_HUB75_TRANSFERS);
	}
	return (latched < WHOLE ? LIT >> (WHOLE - latched) : LIT);
}

/* Writes the words of a plane with no color. */
static void
build_plane(uint16_t words[SMLM_HUB75_PAIRS][SMLM_HUB75_CLOCKS], uint32_t plane)
{
	for (uint32_t pair = 0; pair < SMLM_HUB75_PAIRS; pair++) {
		const uint32_t lit = lit_clocks(plane, pair);
		const uint32_t before =
		    (pair + SMLM_HUB75_PAIRS - 1) % SMLM_HUB75_PAIRS;

		for (uint32_t clock = 0; clock < SMLM_HUB75_CLOCKS; clock++) {
			uint32_t word = SMLM_HUB75_DARK;

			if (clock >= FIRST_LIT && clock < FIRST_LIT + lit)
				word = 0;
			if (clock == LATCHED)
				word |= SMLM_HUB75_LATCH;
			word |= (clock <= LATCHED ? before : pair) <<
			    SMLM_HUB75_ADDRESS_SHIFT;
			words[pair][clock] = (uint16_t)word;
		}
	}
}

/* Writes what no show changes: a frame's words but for the colors, and its list. */
static void
build(smlm_hub75_frame_t *frame)
{
	for (uint32_t plane = 0; plane < SMLM_HUB75_PLANES; plane++)
		build_plane(frame->words[plane], plane);
	for (uint32_t place = 0; place < SMLM_HUB75_TRANSFERS; place++)
		smlm_hub75_block_plane(&frame->list, place,
		    frame->words[plane_at(place)][0]);
}

/* The frame that the program writes. */
static smlm_hub75_frame_t *
drawn_frame(smlm_hub75_place_t *place)
{
	return (&place->frames[atomic_load(&place->drawn)]);
}

/* The other one, which the block sends if it sends any. */
static smlm_hub75_frame_t *
shown_frame(smlm_hub75_place_t *place)
{
	return (&place->frames[1 - atomic_load(&place->drawn)]);
}

static smlm_hub75_t *
panel_of(const smlm_color_led_generator_t *generator)
{
	const smlm_hub75_port_t *const port = generator->port;

	return (port->panel);
}

/* A bit of each color line in each plane; the first byte is the red line's. */
static void
panel_store(const smlm_color_led_generator_t *generator, void *place,
    uint32_t pixel, uint32_t wire)
{
	smlm_hub75_frame_t *const frame = drawn_frame(place);
	const uint32_t row = pixel / SMLM_HUB75_COLUMNS;
	const uint32_t column = pixel % SMLM_HUB75_COLUMNS;
	const uint32_t half = row < SMLM_HUB75_PAIRS ? 0 : SMLM_HUB75_LOWER_SHIFT;

	(void)generator;
	for (uint32_t plane = 0; plane < SMLM_HUB75_PLANES; plane++) {
		uint16_t *const word =
		    &frame->words[plane][row % SMLM_HUB75_PAIRS][column];
		const uint32_t bits =
		    (wire >> 24 >> plane & 1) * SMLM_HUB75_RED |
		    (wire >> 16 >> plane & 1) * SMLM_HUB75_GREEN |
		    (wire >> 8 >> plane & 1) * SMLM_HUB75_BLUE;

		*word = (uint16_t)(
		    (*word & ~((uint32_t)COLORS << half)) | bits << half);
	}
}

static void
panel_off(const smlm_color_led_generator_t *generator, void *place)
{
	smlm_hub75_frame_t *const frame = drawn_frame(place);
	const uint32_t colors = COLORS | COLORS << SMLM_HUB75_LOWER_SHIFT;

	(void)generator;
	for (uint32_t plane = 0; plane < SMLM_HUB75_PLANES; plane++)
		for (uint32_t pair = 0; pair < SMLM_HUB75_PAIRS; pair++)
			for (uint32_t i = 0; i < SMLM_HUB75_CLOCKS; i++)
				frame->words[plane][pair][i] &= (uint16_t)~colors;
}

/*
 * The two stores of a show.  The program's list still leads to the shown one, from
 * the show before, so it is closed on itself first: the DMA that came to it by the
 * second store could otherwise go back to the frame that the program gets.
 */
static void
link_lists(smlm_hub75_place_t *place)
{
	smlm_hub75_frame_t *const frame = drawn_frame(place);

	smlm_hub75_block_link(&frame->list, &frame->list);
	smlm_hub75_block_link(&shown_frame(place)->list, &frame->list);
}

static void
panel_start(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	smlm_hub75_t *const panel = panel_of(generator);

	(void)bytes;
	link_lists(place);
	if (atomic_load(&panel->sent) == NULL) {
		/* A new list has until the look after the next one to end. */
		atomic_store(&panel->alive, 1);
		atomic_store(&panel->sent, place);
		smlm_hub75_block_start(&drawn_frame(place)->list);
	}
	smlm_hub75_block_report(true);
}

/*
 * The one way to stop: with the line still low, a pair of rows would stay lit.  A
 * proof that came between the steps would give the line away again.
 */
void
smlm_hub75_dark(void)
{
	smlm_hub75_block_report(false);
	smlm_hub75_block_dark();
	(void)smlm_hub75_block_stop();
}

/*
 * A stop that a start may follow: the looks ask for no list any more, and with the
 * DMA at rest nothing leads to the place.
 */
static void
stop(smlm_hub75_t *panel)
{
	smlm_hub75_dark();
	atomic_store(&panel->sent, NULL);
}

/* The first call for a place, which comes to it cleared, is its configuration's. */
static bool
panel_darken(smlm_color_led_generator_t *generator, void *place, uint32_t bytes)
{
	smlm_hub75_place_t *const to = place;

	(void)bytes;
	stop(panel_of(generator));
	if (!to->built) {
		build(&to->frames[0]);
		build(&to->frames[1]);
		to->built = true;
	}
	return (false);
}

const smlm_color_led_functions_t smlm_hub75_functions = {
	.store = panel_store, .off = panel_off,
	.start = panel_start, .darken = panel_darken,
};

/*
 * The DMA is in the new list, which leads to itself alone: the shown frame becomes
 * the program's, with the same picture, and no more ends are of interest.  The line is
 * the block's from the first such proof on, since the panel has no row of an earlier
 * holder any more, unless a holder's end has waited for the proof and stopped the
 * list.
 */
static void
change_frames(smlm_hub75_t *panel, smlm_hub75_place_t *place)
{
	smlm_hub75_frame_t *const shown = shown_frame(place);

	smlm_hub75_block_report(false);
	memcpy(shown->words, drawn_frame(place)->words, sizeof(shown->words));
	atomic_store(&place->drawn, 1 - atomic_load(&place->drawn));
	smlm_color_led_ended(place->generator);
	if (atomic_load(&panel->sent) != NULL)
		smlm_hub75_block_light();
}

void
smlm_hub75_interrupted(smlm_hub75_t *panel)
{
	smlm_hub75_place_t *const place = atomic_load(&panel->sent);
	smlm_hub75_end_t end;

	/* An interrupt that stayed pending behind a stop. */
	if (place == NULL)
		return;
	/* The list is still to run, so the next looks find that it does not. */
	if (smlm_hub75_block_failed()) {
		smlm_hub75_dark();
		return;
	}
	end = smlm_hub75_block_ended(&drawn_frame(place)->list);
	if (end == SMLM_HUB75_NO_END)
		return;
	atomic_store(&panel->alive, 1);
	/*
	 * The first list that ends after a show may be the old one, and go round once
	 * more, where the DMA had read its link before.  Only the program's list is
	 * proof, and only a show sends it.
	 */
	if (end == SMLM_HUB75_END_IN)
		change_frames(panel, place);
}

/* No frame is out where no list is sent, and an end with none out changes nothing. */
void
smlm_hub75_quiesce(smlm_hub75_t *panel)
{
	smlm_hub75_place_t *const place = atomic_load(&panel->sent);

	stop(panel);
	if (place != NULL)
		smlm_color_led_ended(place->generator);
}

/*
 * A report that the look takes is lost to the handler, which has the next one, a
 * refresh later.
 */
bool
smlm_hub75_look(smlm_hub75_t *panel)
{
	smlm_hub75_place_t *const place = atomic_load(&panel->sent);

	if (place == NULL)
		return (true);
	if (smlm_hub75_block_ended(&drawn_frame(place)->list) !=
	    SMLM_HUB75_NO_END)
		atomic_store(&panel->alive, 1);
	return (atomic_exchange(&panel->alive, 0) != 0);
}
