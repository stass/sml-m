/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The driver of a HUB75 panel, under the driver of color LEDs and over a stand-in
 * of the block and the panel.  Both drivers are compiled in here with their
 * atomic words and copies instrumented, so that the block goes on, and
 * interrupts, before any access, and every copy is counted and judged.
 */

#include <stdatomic.h>
#include <string.h>

#include "hub75_stand_in.h"
#include "pin.h"
#include "unit.h"

/* The accesses until the block goes on for some transfers; 0 for never. */
static uint32_t accesses;
static uint32_t transfers;

static void
interrupted(void)
{
	if (accesses != 0 && --accesses == 0)
		smlm_hub75_stand_in_run(transfers);
}

#undef atomic_load
#undef atomic_store
#undef atomic_exchange
#define	atomic_load(word)						\
	(interrupted(), atomic_load_explicit((word), memory_order_seq_cst))
#define	atomic_store(word, value)					\
	(interrupted(),							\
	atomic_store_explicit((word), (value), memory_order_seq_cst))
#define	atomic_exchange(word, value)					\
	(interrupted(),							\
	atomic_exchange_explicit((word), (value), memory_order_seq_cst))

static uint32_t copies;
static uint32_t copied;
static uint32_t copies_refused;
static void	copy(void *to, const void *from, size_t size);

#define	__builtin_memcpy	copy
#define	smlm_hub75_block_link(list, next)				\
	(interrupted(), smlm_hub75_block_link((list), (next)))
#include SMLM_COLOR_LED_SOURCE
#include SMLM_HUB75_SOURCE
#undef __builtin_memcpy
#undef smlm_hub75_block_link

enum {
	PAD = SMLM_HUB75_STAND_IN_PAD,
	OK = 0,
	SET_BUSY = SMLM_KINDS_ERROR_ColorLed_strip_set_Busy,
	SET_RANGE = SMLM_KINDS_ERROR_ColorLed_strip_set_Range,
	SHOW_BUSY = SMLM_KINDS_ERROR_ColorLed_strip_show_Busy,
	ALL_TRANSFERS = SMLM_HUB75_TRANSFERS,
	/* Longer than any change of frames, in transfers. */
	SETTLED = 4 * ALL_TRANSFERS,
	SHOWS = 8,
};

SMLM_HUB75_PANEL(generator);
static smlm_hub75_t *const panel = &generator_panel;

/* What the load reserves for the panel, which has the other one with each engine. */
static smlm_hub75_place_t reserved[2];
static smlm_hub75_place_t *place = &reserved[0];
static smlm_hub75_stand_in_t *const block = &smlm_hub75_stand_in;
static const smlm_device_t table[] = {
	SMLM_HUB75_ENTRY(0, "HUB75", PAD, generator)
};

/*
 * The pictures of the shows that were accepted, and the one that the program
 * draws.  Every refresh is of one of them, and no refresh is of one before.
 */
static uint32_t drawing[SMLM_HUB75_PIXELS];
static uint32_t pictures[1 + SHOWS][SMLM_HUB75_PIXELS];
static uint32_t shown;			/* pictures */
static uint32_t seen;			/* the picture of the last whole refresh */
static uint32_t whole_refreshes;
static uint32_t wrong_refreshes;

/* A frame that is copied into is the program's and out of the DMA's reach. */
static void
copy(void *to, const void *from, size_t size)
{
	const smlm_hub75_frame_t *const frame =
	    to == place->frames[0].words ? &place->frames[0] : &place->frames[1];

	copies++;
	copied += (uint32_t)size;
	if (to != frame->words || smlm_hub75_stand_in_reaches(frame))
		copies_refused++;
	memmove(to, from, size);
}

static bool
light_is_of(const smlm_hub75_light_t *light, const uint32_t picture[], bool whole)
{
	for (uint32_t i = 0; i < SMLM_HUB75_PIXELS; i++)
		for (uint32_t color = 0; color < 3; color++) {
			const uint32_t clocks = SMLM_HUB75_STAND_IN_STEP *
			    (picture[i] >> (16 - 8 * color) & 0xff);

			if (light->clocks[i][color] > clocks ||
			    (whole && light->clocks[i][color] != clocks))
				return (false);
		}
	return (true);
}

static void
refreshed(const smlm_hub75_light_t *light, bool whole)
{
	uint32_t picture = seen;

	while (picture <= shown && !light_is_of(light, pictures[picture], whole))
		picture++;
	if (picture > shown) {
		wrong_refreshes++;
		return;
	}
	if (whole) {
		seen = picture;
		whole_refreshes++;
	}
}

static uint32_t
set(uint32_t index, uint32_t color)
{
	const uint32_t status = (uint32_t)
	    smlm_color_led_calls[SMLM_KINDS_OPERATION_ColorLed_strip_set](
	    place, index, color, 0);

	if (status == OK)
		drawing[index] = color;
	return (status);
}

/* A show, whose picture may be sent from its first store on. */
static uint32_t
show(void)
{
	uint32_t status;

	memcpy(pictures[shown + 1], drawing, sizeof(drawing));
	shown++;
	status = (uint32_t)
	    smlm_color_led_calls[SMLM_KINDS_OPERATION_ColorLed_strip_show](
	    place, 0, 0, 0);
	if (status != OK)
		shown--;
	return (status);
}

/* An engine's load and configuration of the panel, for a line that states order. */
static void
configure_panel(uint32_t order)
{
	const int64_t parameters[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] = order,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = SMLM_HUB75_PIXELS,
	};

	place = &reserved[place == &reserved[0]];
	memset(place, 0, sizeof(*place));
	table[0].configure(table[0].state, table[0].ready, place, parameters, NULL,
	    SMLM_KINDS_END_ColorLed_strip_off);
}

/* The apps' start after a reset of the chip, on a panel that is left as it was. */
static void
configure_order(uint32_t ahead, uint32_t late, uint32_t order)
{
	accesses = 0;
	copies = copies_refused = 0;
	copied = 0;
	shown = seen = whole_refreshes = wrong_refreshes = 0;
	memset(drawing, 0, sizeof(drawing));
	memset(pictures, 0, sizeof(pictures));
	memset(panel, 0, sizeof(*panel));
	generator = (smlm_color_led_generator_t){
	    .functions = &smlm_hub75_functions, .port = &generator_port };
	smlm_hub75_stand_in_reset(panel);
	block->ahead = ahead;
	block->late = late;
	block->refreshed = refreshed;
	configure_panel(order);
}

/* The same for a line without an order. */
static void
configure(uint32_t ahead, uint32_t late)
{
	configure_order(ahead, late,
	    SMLM_KINDS_WORD_ColorLed_strip_order_default);
}

/* A picture of its own for each number, with every bit of each color in use. */
static uint32_t
color_of(uint32_t number, uint32_t index)
{
	return ((index * 0x10db5 + number * 0x35a7b1) & 0xffffff);
}

/* Changes every one in step pixels to the picture number's. */
static void
draw(smlm_unit_t *unit, uint32_t number, uint32_t step)
{
	for (uint32_t i = number % step; i < SMLM_HUB75_PIXELS; i += step)
		SMLM_CHECK_EQ(unit, set(i, color_of(number, i)), OK);
}

/* Nothing that a test of every state asks was found. */
static void
check_sound(smlm_unit_t *unit)
{
	SMLM_CHECK_EQ(unit, wrong_refreshes, 0);
	SMLM_CHECK_EQ(unit, block->refused, 0);
	SMLM_CHECK_EQ(unit, copies_refused, 0);
}

/*
 * The apps' start sends nothing, and the frame is the program's at once.  The first
 * show lights the panel with its picture, whatever the panel's latch held.
 */
static void
test_start(smlm_unit_t *unit)
{
	configure(1, 0);
	SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
	SMLM_CHECK_EQ(unit, (uint32_t)smlm_color_led_calls[
	    SMLM_KINDS_OPERATION_ColorLed_strip_length](place, 0, 0, 0),
	    SMLM_HUB75_PIXELS);
	draw(unit, 1, 1);
	SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
	SMLM_CHECK_EQ(unit, show(), OK);
	SMLM_CHECK(unit, block->running && !block->lit);
	smlm_hub75_stand_in_run(SETTLED);
	SMLM_CHECK(unit, block->lit);
	SMLM_CHECK_EQ(unit, seen, 1);
	SMLM_CHECK_EQ(unit, whole_refreshes, 2);
	check_sound(unit);
}

/*
 * A set or a show during a change of frames is refused and changes nothing; then
 * the frame is as it was shown, so that three changed pixels change three.
 */
static void
test_frame(smlm_unit_t *unit)
{
	configure(1, 0);
	draw(unit, 1, 1);
	SMLM_CHECK_EQ(unit, show(), OK);
	SMLM_CHECK_EQ(unit, set(5, 0xffffff), SET_BUSY);
	SMLM_CHECK_EQ(unit, set(SMLM_HUB75_PIXELS, 0), SET_BUSY);
	SMLM_CHECK_EQ(unit, show(), SHOW_BUSY);
	smlm_hub75_stand_in_run(SETTLED);
	SMLM_CHECK_EQ(unit, seen, 1);
	SMLM_CHECK_EQ(unit, set(0, 0x010203), OK);
	SMLM_CHECK_EQ(unit, set(1023, 0xff0080), OK);
	SMLM_CHECK_EQ(unit, set(2047, 0x80ff01), OK);
	/* A set sends nothing. */
	smlm_hub75_stand_in_run(SETTLED);
	SMLM_CHECK_EQ(unit, seen, 1);
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_run(SETTLED);
	SMLM_CHECK_EQ(unit, seen, 2);
	check_sound(unit);
}

/*
 * Panels wired in each order: each shows the picture under the word that names its
 * wires and under no other, and the one whose lines light their own colors shows it
 * under a line without an order too.
 */
static void
test_orders(smlm_unit_t *unit)
{
	enum { RED, GREEN, BLUE };
	static const struct {
		uint32_t	word;
		uint32_t	wires[3];
	} orders[] = {
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rgb, { RED, GREEN, BLUE } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rbg, { RED, BLUE, GREEN } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_grb, { GREEN, RED, BLUE } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_gbr, { GREEN, BLUE, RED } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_brg, { BLUE, RED, GREEN } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_bgr, { BLUE, GREEN, RED } },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_default,
		    { RED, GREEN, BLUE } },
	};
	enum { ORDERS = sizeof(orders) / sizeof(orders[0]) };

	for (uint32_t wired = 0; wired < ORDERS; wired++)
		for (uint32_t stated = 0; stated < ORDERS; stated++) {
			const bool same = memcmp(orders[wired].wires,
			    orders[stated].wires, sizeof(orders[0].wires)) == 0;

			configure_order(1, 0, orders[stated].word);
			memcpy(block->wires, orders[wired].wires,
			    sizeof(block->wires));
			draw(unit, 1, 1);
			SMLM_CHECK_EQ(unit, show(), OK);
			smlm_hub75_stand_in_run(SETTLED);
			SMLM_CHECK_EQ(unit, wrong_refreshes == 0, same);
			SMLM_CHECK_EQ(unit, seen, same ? 1 : 0);
		}
}

/* An index outside the panel changes nothing. */
static void
test_range(smlm_unit_t *unit)
{
	static const uint32_t outside[] = { SMLM_HUB75_PIXELS, UINT32_MAX,
	    INT32_MAX, (uint32_t)INT32_MIN };
	static smlm_hub75_place_t before;

	configure(1, 0);
	memcpy(&before, place, sizeof(before));
	for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); i++)
		SMLM_CHECK_EQ(unit, set(outside[i], 0xffffff), SET_RANGE);
	SMLM_CHECK(unit, memcmp(before.frames, place->frames,
	    sizeof(before.frames)) == 0);
	SMLM_CHECK_EQ(unit, set(SMLM_HUB75_PIXELS - 1, 1), OK);
}

/* The transfers from a show, just made, until the frame is the program's. */
static uint32_t
transfers_until_free(void)
{
	uint32_t count = 0;

	while (atomic_load(&generator.out) != NULL && count < SETTLED) {
		smlm_hub75_stand_in_run(1);
		count++;
	}
	return (count);
}

/*
 * Shows one after the other, both ways, with the DMA at any place of its list, and
 * going on between any two accesses of a show: every refresh is one picture, a copy
 * falls into no frame that the DMA can reach, and the frame is the program's after
 * at most three refreshes and what the report is late.
 */
static void
test_shows(smlm_unit_t *unit)
{
	/* The later ones longer than a refresh or two, so that ends merge. */
	static const uint32_t lates[] = { 0, 40, 70, 140 };
	const size_t late_count = smlm_hub75_dma_reports_merge ? 4 : 2;
	/* Around the end of a list, where links are read, and in its middle. */
	static const uint32_t places[] = { 0, 30, 61, 62, 63, 64 };
	/* Within a list, and over the whole of the old one or of both. */
	static const uint32_t steps[] = { 1, 2, 70, 140 };
	enum { ACCESSES = 9 };

	for (uint32_t ahead = 0; ahead <= SMLM_HUB75_STAND_IN_AHEAD; ahead++)
	for (size_t l = 0; l < late_count; l++)
	for (uint32_t at = 0; at <= ACCESSES; at++) {
		configure(ahead, lates[l]);
		for (uint32_t i = 1; i < 6; i++) {
			draw(unit, i, 97);
			smlm_hub75_stand_in_run(places[(at + i) % 6]);
			accesses = at;
			transfers = steps[(at + i) % 4];
			SMLM_CHECK_EQ(unit, show(), OK);
			accesses = 0;
			SMLM_CHECK(unit, transfers_until_free() <=
			    3 * ALL_TRANSFERS + lates[l]);
			check_sound(unit);
			if (smlm_unit_failed(unit))
				return;
		}
		smlm_hub75_stand_in_run(2 * ALL_TRANSFERS);
		SMLM_CHECK_EQ(unit, seen, shown);
		check_sound(unit);
	}
}

/*
 * A set changes eight words of the program's frame, whatever is in the others, and a
 * show copies one frame, once.
 */
static void
test_counts(smlm_unit_t *unit)
{
	static uint16_t before[sizeof(place->frames[0].words) / sizeof(uint16_t)];
	const size_t count = sizeof(before) / sizeof(before[0]);
	uint16_t *words;
	uint32_t changed = 0;

	configure(1, 0);
	words = (void *)place->frames[0].words;
	SMLM_CHECK_EQ(unit, sizeof(before), 16896);
	SMLM_CHECK_EQ(unit, set(700, 0), OK);
	/* No word that the driver would write again is as it would write it. */
	for (size_t i = 0; i < count; i++)
		words[i] = (uint16_t)(~words[i] & ~077);
	memcpy(before, words, sizeof(before));
	SMLM_CHECK_EQ(unit, set(700, 0xffffff), OK);
	for (size_t i = 0; i < count; i++)
		changed += words[i] != before[i];
	SMLM_CHECK_EQ(unit, changed, 8);

	configure(1, 0);
	for (uint32_t i = 1; i <= 3; i++) {
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK_EQ(unit, copies, i - 1);
		smlm_hub75_stand_in_run(SETTLED);
		SMLM_CHECK_EQ(unit, copies, i);
		SMLM_CHECK_EQ(unit, copied, i * 16896);
	}
}

/* No interrupt comes for a refresh, in a second of them. */
static void
test_quiet(smlm_unit_t *unit)
{
	uint32_t interrupts;

	configure(1, 0);
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_run(SETTLED);
	interrupts = block->interrupts;
	SMLM_CHECK(unit, interrupts <= 3);
	smlm_hub75_stand_in_run(145 * ALL_TRANSFERS);
	SMLM_CHECK_EQ(unit, block->interrupts, interrupts);
	check_sound(unit);
}

/*
 * A holder's end with a change of frames under way or none, the DMA at any place and
 * going on between any two accesses: the panel is dark when the change has ended,
 * and the next holder's picture has its one pixel alone.
 */
static void
test_end(smlm_unit_t *unit)
{
	enum { ACCESSES = 12 };
	/* The last of them before the proof, which then falls into the reset. */
	static const uint32_t runs[] = { 0, 65, 130, SETTLED };

	for (size_t r = 0; r < sizeof(runs) / sizeof(runs[0]); r++)
	for (uint32_t at = 0; at <= ACCESSES; at++) {
		configure(1, 1);
		for (uint32_t holder = 0; holder < 2; holder++) {
			for (uint32_t i = 0; i < SMLM_HUB75_PIXELS; i++)
				drawing[i] = 0;
			SMLM_CHECK_EQ(unit, set(holder * 2000, 0x112233), OK);
			SMLM_CHECK_EQ(unit, show(), OK);
			smlm_hub75_stand_in_run(SETTLED);
			SMLM_CHECK_EQ(unit, seen, shown);
			SMLM_CHECK_EQ(unit, set(5, 0xffffff), OK);
			SMLM_CHECK_EQ(unit, show(), OK);
			smlm_hub75_stand_in_run(runs[r]);
			accesses = at;
			transfers = 65;
			smlm_color_led_reset(place,
			    SMLM_KINDS_END_ColorLed_strip_off);
			accesses = 0;
			if (runs[r] == SETTLED)
				SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
			else if (block->running)
				SMLM_CHECK_EQ(unit, set(0, 1), SET_BUSY);
			smlm_hub75_stand_in_run(SETTLED);
			SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
			SMLM_CHECK(unit, smlm_hub75_look(panel));
			SMLM_CHECK(unit, smlm_hub75_look(panel));
			check_sound(unit);
			if (smlm_unit_failed(unit))
				return;
		}
	}
}

/*
 * A holder that ends before the proof of its first show has shown nothing, since the
 * panel was dark until then.
 */
static void
test_end_before_light(smlm_unit_t *unit)
{
	configure(1, 0);
	SMLM_CHECK_EQ(unit, set(0, 0xffffff), OK);
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_color_led_reset(place,
	    SMLM_KINDS_END_ColorLed_strip_off);
	smlm_hub75_stand_in_run(SETTLED);
	SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
	SMLM_CHECK_EQ(unit, block->lights, 0);
	check_sound(unit);
}

/*
 * The place of an engine that was given up is another's memory: neither the looks nor an
 * interrupt that stayed pending read or change it.
 */
static void
hand_on(smlm_unit_t *unit)
{
	static smlm_hub75_place_t others;

	SMLM_CHECK(unit, atomic_load(&panel->sent) == NULL);
	SMLM_CHECK(unit, atomic_load(&generator.out) == NULL);
	if (smlm_unit_failed(unit))
		return;
	memset(&others, 0xa5, sizeof(others));
	memcpy(place, &others, sizeof(others));
	smlm_hub75_interrupted(panel);
	SMLM_CHECK(unit, smlm_hub75_look(panel));
	smlm_hub75_quiesce(panel);
	SMLM_CHECK(unit, memcmp(place, &others, sizeof(others)) == 0);
}

/*
 * An engine that is given up at any place of a show, with its panel reset or not: no
 * proof is taken any more, and the port's quiesce leaves the panel dark, the frame
 * the program's, the looks content and nothing that leads to the place.  The next
 * engine's first picture is shown from a place of its own and stays.
 */
static void
test_given_up(smlm_unit_t *unit)
{
	/* The transfers since the last show, whose proof has come or has not. */
	static const uint32_t runs[] = { 0, 1, 32, 64, 65, 130, SETTLED };

	for (size_t r = 0; r < sizeof(runs) / sizeof(runs[0]); r++)
	for (uint32_t shows = 0; shows <= 2; shows++)
	for (uint32_t reset = 0; reset <= 1; reset++) {
		configure(1, 1);
		if (shows == 2) {
			SMLM_CHECK_EQ(unit, show(), OK);
			smlm_hub75_stand_in_run(SETTLED);
		}
		if (shows != 0)
			SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(runs[r]);
		if (reset != 0)
			smlm_color_led_reset(place,
			    SMLM_KINDS_END_ColorLed_strip_off);
		/* The panel's line is off from here on. */
		block->handling = true;
		smlm_hub75_quiesce(panel);
		SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		SMLM_CHECK_EQ(unit, set(7, 0x112233), OK);
		hand_on(unit);
		block->handling = false;

		configure_panel(SMLM_KINDS_WORD_ColorLed_strip_order_default);
		/* Each row of either frame begins dark where the frame was built. */
		for (uint32_t i = 0; i < 2; i++)
			SMLM_CHECK(unit, (place->frames[i].words[0][0][0] &
			    SMLM_HUB75_DARK) != 0);
		if (smlm_unit_failed(unit))
			return;
		memset(drawing, 0, sizeof(drawing));
		SMLM_CHECK_EQ(unit, set(9, 0x445566), OK);
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(SETTLED);
		SMLM_CHECK(unit, block->lit);
		SMLM_CHECK_EQ(unit, seen, shown);
		check_sound(unit);
		if (smlm_unit_failed(unit))
			return;
	}
}

/* The memory of an engine that was given up with its panel lit, with no look before. */
static void
test_handed_on(smlm_unit_t *unit)
{
	configure(1, 0);
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_run(SETTLED);
	block->handling = true;
	smlm_hub75_quiesce(panel);
	hand_on(unit);
	block->handling = false;
	check_sound(unit);
}

/* Whether the panel has signaled, and rung the bell, since the last look. */
static bool
signaled(void)
{
	const bool told = generator.ready.signaled != 0 && block->rings != 0;

	generator.ready.signaled = 0;
	block->rings = 0;
	return (told);
}

/* A program that was refused is told once the frame is its own, and no other. */
static void
test_signal(smlm_unit_t *unit)
{
	enum { NOTHING, A_SET, A_SHOW, CASES };

	for (uint32_t ends = 0; ends <= 1; ends++)
	for (uint32_t refused = NOTHING; refused < CASES; refused++) {
		configure(1, 0);
		SMLM_CHECK_EQ(unit, show(), OK);
		if (ends != 0)
			smlm_color_led_reset(place,
			    SMLM_KINDS_END_ColorLed_strip_off);
		if (refused == A_SET)
			SMLM_CHECK_EQ(unit, set(0, 1), SET_BUSY);
		if (refused == A_SHOW)
			SMLM_CHECK_EQ(unit, show(), SHOW_BUSY);
		SMLM_CHECK(unit, !signaled());
		smlm_hub75_stand_in_run(SETTLED);
		SMLM_CHECK_EQ(unit, signaled(), refused != NOTHING);
		SMLM_CHECK_EQ(unit, set(0, 1), OK);
		smlm_hub75_stand_in_run(SETTLED);
		SMLM_CHECK(unit, !signaled());
	}
}

/*
 * A list that stops by itself after one end that followed a look: that end passes
 * the next look, and the one after it fails.
 */
static void
test_look(smlm_unit_t *unit)
{
	configure(1, 0);
	SMLM_CHECK(unit, smlm_hub75_look(panel));
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_run(SETTLED);
	for (uint32_t i = 0; i < 4; i++) {
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		smlm_hub75_stand_in_run(ALL_TRANSFERS);
	}
	smlm_hub75_stand_in_halt(false);
	SMLM_CHECK(unit, smlm_hub75_look(panel));
	SMLM_CHECK(unit, !smlm_hub75_look(panel));
	SMLM_CHECK(unit, block->lit);
	smlm_hub75_dark();
	SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
	check_sound(unit);
}

/*
 * A first show just before a look is no failure there, and its list is one at the
 * next look if it never ends.  So is that of a next holder.
 */
static void
test_look_at_new_list(smlm_unit_t *unit)
{
	configure(1, 0);
	for (uint32_t holder = 0; holder < 2; holder++) {
		SMLM_CHECK_EQ(unit, show(), OK);
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		smlm_hub75_stand_in_run(SETTLED);
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		smlm_color_led_reset(place,
		    SMLM_KINDS_END_ColorLed_strip_off);
		SMLM_CHECK(unit, smlm_hub75_look(panel));
	}
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_halt(false);
	SMLM_CHECK(unit, smlm_hub75_look(panel));
	SMLM_CHECK(unit, !smlm_hub75_look(panel));
}

/*
 * The DMA goes on at any access of a look during a change of frames: no list that
 * runs is called stopped.
 */
static void
test_look_race(smlm_unit_t *unit)
{
	enum { ACCESSES = 3 };
	/* Around the ends of the old list and of the new one. */
	static const uint32_t places[] = { 65, 66, 128, 129, 130 };

	for (uint32_t at = 0; at <= ACCESSES; at++)
	for (size_t p = 0; p < sizeof(places) / sizeof(places[0]); p++) {
		configure(1, 0);
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(SETTLED);
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(places[p]);
		accesses = at;
		transfers = 1;
		SMLM_CHECK(unit, smlm_hub75_look(panel));
		accesses = 0;
		SMLM_CHECK(unit, transfers_until_free() <= 3 * ALL_TRANSFERS);
		check_sound(unit);
		if (smlm_unit_failed(unit))
			return;
	}
}

/*
 * A look that takes the report of the new list's end before the handler does: the
 * change of frames ends one refresh later.
 */
static void
test_look_takes_proof(smlm_unit_t *unit)
{
	configure(1, 0);
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_run(ALL_TRANSFERS - 1);
	block->handling = true;
	smlm_hub75_stand_in_run(1);
	SMLM_CHECK(unit, smlm_hub75_look(panel));
	block->handling = false;
	SMLM_CHECK_EQ(unit, set(0, 1), SET_BUSY);
	SMLM_CHECK_EQ(unit, transfers_until_free(), ALL_TRANSFERS);
	SMLM_CHECK_EQ(unit, set(0, 1), OK);
	check_sound(unit);
}

/*
 * An error of the DMA turns the panel dark at once where it interrupts, during a change
 * of frames for either DMA, and the looks find the list stopped.  A holder's end after
 * it is a new start.
 */
static void
test_error(smlm_unit_t *unit)
{
	for (uint32_t run = 0; run <= SETTLED; run += SETTLED / 2) {
		configure(1, 0);
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(run);
		smlm_hub75_stand_in_halt(true);
		SMLM_CHECK_EQ(unit, smlm_hub75_stand_in_is_dark(),
		    run == 0 || smlm_hub75_dma_errors_interrupt);
		(void)smlm_hub75_look(panel);
		SMLM_CHECK(unit, !smlm_hub75_look(panel));
		smlm_hub75_dark();
		SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
		check_sound(unit);
	}
	smlm_color_led_reset(place,
	    SMLM_KINDS_END_ColorLed_strip_off);
	SMLM_CHECK(unit, smlm_hub75_look(panel));
	SMLM_CHECK_EQ(unit, set(9, 0xffffff), OK);
	SMLM_CHECK_EQ(unit, show(), OK);
	smlm_hub75_stand_in_run(SETTLED);
	SMLM_CHECK(unit, block->lit);
	SMLM_CHECK_EQ(unit, seen, shown);
	check_sound(unit);
}

/* The fatal hook's call, at any place of two shows and before the first. */
static void
test_fatal(smlm_unit_t *unit)
{
	configure(1, 0);
	smlm_hub75_dark();
	SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
	for (uint32_t run = 0; run < 3 * ALL_TRANSFERS; run += 16) {
		configure(1, 0);
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(2 * ALL_TRANSFERS);
		SMLM_CHECK_EQ(unit, show(), OK);
		smlm_hub75_stand_in_run(run);
		smlm_hub75_dark();
		SMLM_CHECK(unit, smlm_hub75_stand_in_is_dark());
		check_sound(unit);
	}
}

/*
 * The entry admits the panel's length, every order but those with white, that of a line
 * without one among them, and off, and states the bytes of a place.
 */
static void
test_entry(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	word;
		bool		is_admitted;
	} orders[] = {
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rgb, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rbg, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_grb, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_gbr, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_brg, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_bgr, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_default, true },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_grbw, false },
		{ SMLM_KINDS_WORD_ColorLed_strip_order_rgbw, false },
	};
	const smlm_range_t *const order =
	    &table[0].admits[SMLM_KINDS_PARAMETER_ColorLed_strip_order];
	const smlm_range_t *const pixels =
	    &table[0].admits[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels];
	static_assert(sizeof(orders) / sizeof(orders[0]) ==
	    SMLM_KINDS_GREATEST_ColorLed_strip_order + 1, "every word");

	SMLM_CHECK_EQ(unit, table[0].end_count, 1);
	SMLM_CHECK_EQ(unit, table[0].ends[0], SMLM_KINDS_END_ColorLed_strip_off);
	for (size_t i = 0; i < sizeof(orders) / sizeof(orders[0]); i++)
		SMLM_CHECK_EQ(unit, order->least <= orders[i].word &&
		    orders[i].word <= order->greatest, orders[i].is_admitted);
	SMLM_CHECK_EQ(unit, pixels->least, 2048);
	SMLM_CHECK_EQ(unit, pixels->greatest, 2048);
	SMLM_CHECK_EQ(unit, table[0].storage.fixed, sizeof(*place));
	SMLM_CHECK_EQ(unit, table[0].storage.each, 0);
}

int
main(int argc, char *argv[])
{
	static const smlm_unit_case_t cases[] = {
		SMLM_UNIT_CASE(test_start),
		SMLM_UNIT_CASE(test_frame),
		SMLM_UNIT_CASE(test_orders),
		SMLM_UNIT_CASE(test_range),
		SMLM_UNIT_CASE(test_shows),
		SMLM_UNIT_CASE(test_counts),
		SMLM_UNIT_CASE(test_quiet),
		SMLM_UNIT_CASE(test_end),
		SMLM_UNIT_CASE(test_end_before_light),
		SMLM_UNIT_CASE(test_given_up),
		SMLM_UNIT_CASE(test_handed_on),
		SMLM_UNIT_CASE(test_signal),
		SMLM_UNIT_CASE(test_look),
		SMLM_UNIT_CASE(test_look_at_new_list),
		SMLM_UNIT_CASE(test_look_race),
		SMLM_UNIT_CASE(test_look_takes_proof),
		SMLM_UNIT_CASE(test_error),
		SMLM_UNIT_CASE(test_fatal),
		SMLM_UNIT_CASE(test_entry),
	};

	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]),
	    argc, argv));
}
