/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A program that says the steps and the presses of the T-Deck's trackball, over the board's
 * table and the driver of inputs, with a hand on the ball:
 *
 *	zephyr_trackball IMAGE
 *
 * A sensor's pad changes its level at each step.  Steps between two looks of the program's
 * are one where their number is odd and none where it is even, since a look finds a level
 * and no count.  The button's contacts bounce at both ends of a press, and once within one.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "start.h"

enum { UP = 3, DOWN = 15, LEFT = 1, RIGHT = 2, PRESS = 0, PADS = 49 };

enum {
	TICKS_IN_MS = 10,
	IMAGE_BYTES = 65536,
	ARENA_BYTES = 128 * 1024,
	GRANT = 100000,
	LAST_MS = 1600,
	/* Many more than the hand asks for: a program that never waits ends the test. */
	MOST_PASSES = 1000,
};

/* What the hand does: so many changes of a pad, all before the program runs again. */
static const struct {
	uint32_t	at_ms;
	uint32_t	pad;
	uint32_t	changes;
} hand[] = {
	{ 100, UP, 1 }, { 200, DOWN, 1 }, { 300, LEFT, 1 }, { 400, RIGHT, 1 },
	{ 500, UP, 1 },
	{ 600, DOWN, 3 },
	{ 700, LEFT, 2 },
	{ 800, PRESS, 1 }, { 801, PRESS, 1 }, { 802, PRESS, 1 }, { 804, PRESS, 2 },
	{ 850, PRESS, 2 },
	{ 900, RIGHT, 1 },
	{ 1000, PRESS, 1 }, { 1001, PRESS, 1 }, { 1003, PRESS, 1 },
	{ 1200, PRESS, 1 }, { 1201, PRESS, 2 },
	{ 1250, PRESS, 1 },
	{ 1300, UP, 1 }, { 1300, LEFT, 1 },
};

/* The second "down" is three steps, and the two steps of LEFT at once are no line. */
static const char expected[] =
    " up down left right up down press right press up left";

const uint32_t smlm_zephyr_tick_hz = 1000 * TICKS_IN_MS;

typedef struct pad {
	bool	claimed;
	bool	low;
	bool	asked;		/* to report, once it is high or low as wanted says */
	bool	wanted;
} pad_t;

static pad_t pads[PADS];
static uint64_t now;
static bool rung;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- the port's glue ---------------------------------------------------- */

static void
report(uint32_t pin)
{
	if (!pads[pin].asked || pads[pin].wanted == pads[pin].low)
		return;
	pads[pin].asked = false;
	smlm_zephyr_pin_changed(pin);
}

void
smlm_zephyr_pin_release(uint32_t pin)
{
	(void)pin;
	CHECK(false && "no pad of the ball is an output");
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	(void)high;
	smlm_zephyr_pin_release(pin);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	CHECK(pin < PADS && up && !down);
	pads[pin].claimed = true;
	pads[pin].asked = false;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	CHECK(pin < PADS && pads[pin].claimed);
	return (!pads[pin].low);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	CHECK(pin < PADS && pads[pin].claimed);
	pads[pin].asked = true;
	pads[pin].wanted = high;
	report(pin);
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	pads[pin].asked = false;
}

uint64_t	smlm_zephyr_now(void)			{ return (now); }
void		smlm_zephyr_alarm(uint64_t at)		{ (void)at; }
bool		smlm_zephyr_alarm_set(void)		{ return (false); }
void		smlm_zephyr_doorbell_ring(void)		{ rung = true; }
void		smlm_zephyr_doorbell_clear(void)	{ rung = false; }

static void
move_ball(void)
{
	for (size_t i = 0; i < sizeof(hand) / sizeof(hand[0]); i++) {
		if (hand[i].at_ms * TICKS_IN_MS != now)
			continue;
		for (uint32_t j = 0; j < hand[i].changes; j++) {
			pads[hand[i].pad].low = !pads[hand[i].pad].low;
			report(hand[i].pad);
		}
	}
}

void
smlm_zephyr_idle_until(uint64_t wake)
{
	while (!rung && now < wake && now < LAST_MS * TICKS_IN_MS) {
		now++;
		move_ball();
	}
}

/* ---- the program -------------------------------------------------------- */

static smlm_image_t
read_image(const char *path)
{
	alignas(8) static uint8_t bytes[IMAGE_BYTES];
	FILE *file = fopen(path, "rb");
	size_t size;

	CHECK(file != NULL);
	size = fread(bytes, 1, sizeof(bytes), file);
	CHECK(size > 0 && size < sizeof(bytes));
	(void)fclose(file);
	return ((smlm_image_t){ .bytes = bytes, .size = size });
}

/* Adds what the program said since to the lines, each behind a space. */
static void
take_lines(smlm_engine_t *engine, char *lines, size_t room)
{
	const smlm_app_id_t app = { .number = 1 };
	smlm_text_item_t item;

	while (smlm_text_next(engine, app, &item) && item.kind == SMLM_TEXT_RECORD) {
		const size_t used = strlen(lines);

		CHECK(used + 2 + item.first_bytes + item.second_bytes <= room);
		(void)snprintf(lines + used, room - used, " %.*s%.*s",
		    (int)item.first_bytes, (const char *)item.first,
		    (int)item.second_bytes, (const char *)item.second);
		CHECK(smlm_text_release(engine, app, item.number + 1));
	}
}

int
main(int argc, char *argv[])
{
	alignas(16) static uint8_t bytes[ARENA_BYTES];
	const smlm_arena_t arena = { .base = bytes, .bytes = sizeof(bytes),
	    .memory_class = SMLM_MEMORY_NORMAL };
	char lines[256] = "";
	smlm_config_t config;
	smlm_engine_t *engine;
	smlm_image_t image;
	uint64_t wake;
	uint32_t passes = 0;

	CHECK(argc == 2);
	image = read_image(argv[1]);
	CHECK(smlm_ready_config(sizeof(bytes), smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_board, &config));
	CHECK(smlm_zephyr_init(&engine, &arena, 1, &config,
	    SMLM_ZEPHYR_CHANCE_STATED) == SMLM_OK);
	CHECK(smlm_ready_load(engine, &image) == SMLM_OK);
	while (now < LAST_MS * TICKS_IN_MS) {
		CHECK(++passes < MOST_PASSES);
		smlm_zephyr_doorbell_clear();
		wake = smlm_run(engine, GRANT, SMLM_NEVER).wake;

		take_lines(engine, lines, sizeof(lines));
		smlm_zephyr_idle_until(wake);
	}
	if (strcmp(lines, expected) != 0) {
		fprintf(stderr, "it said%s\nand not%s\n", lines, expected);
		return (1);
	}
	puts("the trackball");
	return (0);
}
