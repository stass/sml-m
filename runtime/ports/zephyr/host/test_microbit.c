/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The micro:bit V2's table on a host: each name reaches the pad that the board's
 * published pinout gives it, an output drives that pad to its level and an end leaves
 * it so, and an input admits the pulls that the board's own resistors leave of use.  The
 * LEDs' rows and columns are outputs alone, and each column is a contact's pad too.
 *
 *   test_microbit [HEART ARENA_BYTES]
 *
 * With the image of the heart example, and the bytes of the arena that a firmware has,
 * the program runs over the same pads, and the test looks at the LEDs as an eye does: a
 * picture is what two passes over the rows show alike.  Beside it a process computes
 * without rest, so the clock here moves at each reading.
 */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_image.h"
#include "board.h"
#include "input.h"
#include "pins.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"

typedef enum pad { PAD_UNKNOWN, PAD_FREE, PAD_LOW, PAD_HIGH, PAD_INPUT } pad_t;

/*
 * What holds a contact: nothing, a resistor to the supply, or that and a button; or no
 * contact but a line of the LEDs.
 */
typedef enum held { LOOSE, HIGH, BUTTON, LEDS } held_t;

static const struct {
	const char	*name;
	uint32_t	 pad;
	held_t		 held;
} contacts[] = {
	{ "P0", 2, LOOSE }, { "P1", 3, LOOSE }, { "P2", 4, LOOSE },
	{ "P3", 31, LOOSE }, { "P4", 28, LOOSE }, { "P5", 14, BUTTON },
	{ "P6", 32 + 5, LOOSE }, { "P7", 11, LOOSE }, { "P8", 10, LOOSE },
	{ "P9", 9, LOOSE }, { "P10", 30, LOOSE }, { "P11", 23, BUTTON },
	{ "P12", 12, LOOSE }, { "P13", 17, LOOSE }, { "P14", 1, LOOSE },
	{ "P15", 13, LOOSE }, { "P16", 32 + 2, LOOSE }, { "P19", 26, HIGH },
	{ "P20", 32 + 0, HIGH }, { "A", 14, BUTTON }, { "B", 23, BUTTON },
	{ "ROW1", 21, LEDS }, { "ROW2", 22, LEDS }, { "ROW3", 15, LEDS },
	{ "ROW4", 24, LEDS }, { "ROW5", 19, LEDS }, { "COL1", 28, LEDS },
	{ "COL2", 11, LEDS }, { "COL3", 31, LEDS }, { "COL4", 32 + 5, LEDS },
	{ "COL5", 30, LEDS },
};

enum { CONTACTS = sizeof(contacts) / sizeof(contacts[0]) };

static pad_t pads[SMLM_ZEPHYR_PADS];

enum {
	SIDE = 5,
	IMAGE_BYTES = 65536,
	MOST_ARENA_BYTES = 262144,
	/* What a row's turn of 3 ms may last, in ticks. */
	LEAST_TURN = 65,
	GREATEST_TURN = 131,
	/* 3 ms in whole ticks, rounded up, the timer's own period. */
	PERIOD = 99,
	/* The whole run takes 7 s: in 20 something has stopped. */
	LAST_TICK = 20 * 32768,
};

static const uint32_t rows[SIDE] = { 21, 22, 15, 24, 19 };
static const uint32_t columns[SIDE] = { 28, 11, 31, 32 + 5, 30 };

/* What goes by: the n-th picture, from 0, has the place n at its right edge. */
static const char *const greeting[SIDE] = {
	"#..#.####.#....#.....##..#.....",
	"#..#.#....#....#....#..#.#.....",
	"####.###..#....#....#..#.#.....",
	"#..#.#....#....#....#..#.......",
	"#..#.####.####.####..##..#.....",
};

/* The two hearts, row after row from the top, as they come by turns behind it. */
static const char *const hearts[2] = {
	".#.#.##########.###...#..",
	"......#.#..###...#.......",
};
enum { HEARTS_SEEN = 6 };

/* The LEDs: the row that is lit or SIDE, since when, and what the passes showed. */
static struct {
	uint32_t	row, next;
	uint64_t	since, first;
	uint32_t	turns;
	char		pass[SIDE * SIDE + 1], before[SIDE * SIDE + 1];
	char		seen[SIDE * SIDE + 1];
	uint32_t	pictures;
} screen;

const uint32_t smlm_zephyr_tick_hz = 32768;

static uint64_t now, alarm_at = UINT64_MAX;
static jmp_buf ended;
static bool runs;

alignas(8) static uint8_t image[IMAGE_BYTES];
static size_t image_bytes;
alignas(8) static uint8_t arena[MOST_ARENA_BYTES];
static size_t arena_bytes;

#define	CHECK(condition)	check((condition), #condition, __LINE__)

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(1);
}

/* ---- the LEDs ---- */

/* The next picture that an eye sees: a column of the text, or then a heart. */
static void
see_picture(void)
{
	const size_t columns_seen = strlen(greeting[0]);
	const uint32_t n = screen.pictures++;

	memcpy(screen.seen, screen.pass, sizeof(screen.seen));
	if (n >= columns_seen) {
		CHECK(strcmp(screen.seen, hearts[(n - columns_seen) % 2]) == 0);
		if (n + 1 == columns_seen + HEARTS_SEEN)
			longjmp(ended, 1);
		return;
	}
	for (uint32_t y = 0; y < SIDE; y++)
		for (uint32_t x = 0; x < SIDE; x++)
			CHECK(screen.seen[y * SIDE + x] == (n + x + 1 < SIDE ?
			    '.' : greeting[y][n + x + 1 - SIDE]));
}

static void
light_row(uint32_t y)
{
	CHECK(screen.row == SIDE && "one row is lit at a time");
	CHECK(y == screen.next && "each row has its turn");
	if (screen.turns == 0) {
		screen.first = now;
	} else {
		const uint64_t due = screen.first +
		    (uint64_t)screen.turns * PERIOD;

		CHECK(now - screen.since >= LEAST_TURN &&
		    now - screen.since <= GREATEST_TURN);
		CHECK(now + PERIOD / 3 >= due && now <= due + PERIOD / 3 &&
		    "the turns do not drift");
	}
	screen.turns++;
	screen.since = now;
	screen.row = y;
	screen.next = (y + 1) % SIDE;
	for (uint32_t x = 0; x < SIDE; x++)
		screen.pass[y * SIDE + x] = pads[columns[x]] == PAD_LOW ?
		    '#' : '.';
	if (y + 1 < SIDE)
		return;
	if (strcmp(screen.pass, screen.before) == 0 &&
	    strcmp(screen.pass, screen.seen) != 0)
		see_picture();
	memcpy(screen.before, screen.pass, sizeof(screen.before));
}

static void
watch_leds(uint32_t pin, bool high)
{
	for (uint32_t i = 0; i < SIDE; i++) {
		if (pin == columns[i])
			CHECK(screen.row == SIDE &&
			    "no row is lit while the columns change");
		if (pin != rows[i])
			continue;
		if (high)
			light_row(i);
		else if (screen.row == i)
			screen.row = SIDE;
	}
}

/* ---- the glue ---- */

/* No reading finds the time of the one before, though no process waits. */
uint64_t
smlm_zephyr_now(void)
{
	CHECK(now < LAST_TICK && "the pictures go on");
	return (++now);
}

void
smlm_zephyr_alarm(uint64_t at)
{
	alarm_at = at;
}

bool
smlm_zephyr_alarm_set(void)
{
	return (alarm_at != UINT64_MAX);
}

void
smlm_zephyr_doorbell_clear(void)
{
}

void
smlm_zephyr_idle_until(uint64_t wake)
{
	CHECK(wake == 0 && "a process computes");
}

smlm_zephyr_range_t
smlm_zephyr_arena(void)
{
	return ((smlm_zephyr_range_t){ .base = arena, .bytes = arena_bytes });
}

smlm_image_t
smlm_zephyr_app_image(void)
{
	return ((smlm_image_t){ .bytes = image, .size = image_bytes });
}

void
smlm_zephyr_app_failed(uint32_t flashes)
{
	fprintf(stderr, "the program failed: %u\n", (unsigned int)flashes);
	exit(1);
}

void
smlm_zephyr_pin_release(uint32_t pin)
{
	pads[pin] = PAD_FREE;
}

void
smlm_zephyr_pin_drive(uint32_t pin, bool high)
{
	CHECK(pads[pin] != PAD_UNKNOWN && "a pad is released before it is driven");
	pads[pin] = high ? PAD_HIGH : PAD_LOW;
	if (runs)
		watch_leds(pin, high);
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	CHECK(!(up && down));
	pads[pin] = PAD_INPUT;
}

bool
smlm_zephyr_pin_high(uint32_t pin)
{
	return (pads[pin] == PAD_HIGH);
}

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_forget(uint32_t pin)
{
	(void)pin;
}

void
smlm_zephyr_doorbell_ring(void)
{
}

/* ---- the table ---- */

static uint32_t
contact_of(const char *name)
{
	uint32_t i = 0;

	while (strcmp(name, contacts[i].name) != 0)
		CHECK(++i < CONTACTS);
	return (i);
}

static void
test_output(const smlm_device_t *entry, uint32_t pad)
{
	entry->configure(entry->state, NULL, NULL, SMLM_KINDS_END_Pin_output_low);
	CHECK(pads[pad] == PAD_FREE);
	(void)entry->calls[SMLM_KINDS_OPERATION_Pin_output_set](entry->state, 1,
	    0, 0);
	CHECK(pads[pad] == PAD_HIGH);
	entry->reset(entry->state);
	CHECK(pads[pad] == PAD_LOW);
	entry->configure(entry->state, NULL, NULL,
	    SMLM_KINDS_END_Pin_output_release);
	entry->reset(entry->state);
	CHECK(pads[pad] == PAD_FREE);
}

static void
test_input(const smlm_device_t *entry, held_t held)
{
	const smlm_range_t *pull =
	    &entry->admits[SMLM_KINDS_PARAMETER_Pin_input_pull];

	CHECK(entry->ready != NULL);
	CHECK(pull->greatest == SMLM_KINDS_WORD_Pin_input_pull_up);
	CHECK(pull->least == (held == LOOSE ?
	    SMLM_KINDS_WORD_Pin_input_pull_down : held == HIGH ?
	    SMLM_KINDS_WORD_Pin_input_pull_none :
	    SMLM_KINDS_WORD_Pin_input_pull_up));
}

static void
test_table(void)
{
	uint32_t outputs[CONTACTS] = { 0 }, inputs[CONTACTS] = { 0 };

	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *entry = &smlm_board.devices[i];
		const smlm_unit_t *unit = &smlm_board.units[entry->unit];
		uint32_t contact;

		if (unit->pin_count == 0)
			continue;
		contact = contact_of(entry->name);
		CHECK(unit->pin_count == 1 && !unit->firmware);
		CHECK(unit->pins[0] == contacts[contact].pad);
		if (entry->kind == &smlm_kinds_table[SMLM_KINDS_KIND_Pin_output]) {
			test_output(entry, contacts[contact].pad);
			outputs[contact]++;
		} else {
			CHECK(entry->kind ==
			    &smlm_kinds_table[SMLM_KINDS_KIND_Pin_input]);
			test_input(entry, contacts[contact].held);
			inputs[contact]++;
		}
	}
	/* A button would short an output that is high to ground. */
	for (uint32_t i = 0; i < CONTACTS; i++) {
		CHECK(inputs[i] == (contacts[i].held == LEDS ? 0 : 1));
		CHECK(outputs[i] == (contacts[i].held == BUTTON ? 0 : 1));
	}
	puts("the table");
}

static void
test_heart(const char *path)
{
	FILE *file = fopen(path, "rb");

	CHECK(file != NULL);
	image_bytes = fread(image, 1, sizeof(image), file);
	CHECK(image_bytes > 0 && image_bytes < sizeof(image));
	fclose(file);
	memset(pads, 0, sizeof(pads));
	memset(screen.pass, '.', SIDE * SIDE);
	memset(screen.seen, '.', SIDE * SIDE);
	screen.row = SIDE;
	screen.next = 1;	/* the first turn is the second row's */
	runs = true;
	if (setjmp(ended) == 0)
		smlm_zephyr_main();
	puts("the heart");
}

int
main(int argc, char *argv[])
{
	test_table();
	if (argc == 1)
		return (0);
	CHECK(argc == 3);
	arena_bytes = strtoul(argv[2], NULL, 10);
	CHECK(arena_bytes > 0 && arena_bytes <= sizeof(arena));
	test_heart(argv[1]);
	return (0);
}
