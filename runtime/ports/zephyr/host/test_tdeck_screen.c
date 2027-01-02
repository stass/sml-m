/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A picture on the T-Deck's screen, from the program's image over the board's start, its
 * table and the bus's driver to the chip's SPI controller, over a model of that, with the
 * screen's chip at the wires:
 *
 *     test_tdeck_screen PICTURE DRIVEN [FILE]
 *
 * PICTURE draws a box in each corner and four lines of text, and lights the screen then; what is
 * seen goes to FILE as a picture of the format PPM.  DRIVEN asks for the screen's select as an
 * output.  The pads and what the glass needs of its chip are written here again, from the
 * maker's files.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"
#include "spi_bus.h"
#include "spi_model.h"
#include "st7789_model.h"
#include "start.h"

#define	CHECK(condition)	check((condition), #condition, __LINE__)

enum { SUPPLY = 10, SCREEN = 12, CARD = 39, RADIO = 9, COMMAND = 11, LIGHT = 42, PADS = 49 };
/* As the board is held. */
enum { WIDTH = 320, HEIGHT = 240, SIDE = 40 };
enum {
	IMAGE_BYTES = 65536,
	ARENA_BYTES = 128 * 1024,
	SAID_BYTES = 256,
	GRANT = 100000,
	SELECT_NS = 1000,
	/* What the picture lasts at most: ten seconds, in ticks. */
	LAST_TICK = 327680,
};
/* The colors of a dot of 16 bits. */
enum { BLACK = 0, WHITE = 0xffff, RED = 0xf800, GREEN = 0x07e0, BLUE = 0x001f, YELLOW = 0xffe0 };

typedef enum pad { FLOATS, LOW, HIGH } pad_t;

alignas(8) static uint8_t image[IMAGE_BYTES];
alignas(16) static uint8_t arena_bytes[ARENA_BYTES];

static struct {
	pad_t		pads[PADS];	/* but for the wire's own selects */
	smlm_spi_wire_t	wire;		/* the screen, and the card */
	st7789_t	chip;
	uint32_t	bytes;		/* to the screen */
} board;

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(EXIT_FAILURE);
}

/* ---- the port under the engine: the test looks at the engine's wake itself ---- */

void		smlm_zephyr_alarm(uint64_t at)		{ (void)at; }
bool		smlm_zephyr_alarm_set(void)		{ return (false); }
bool		smlm_zephyr_pin_high(uint32_t pin)	{ (void)pin; return (true); }
void		smlm_zephyr_pin_forget(uint32_t pin)	{ (void)pin; }

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_release(uint32_t pin)
{
	CHECK(pin < PADS);
	board.pads[pin] = FLOATS;
}

void
smlm_zephyr_idle_until(uint64_t wake)
{
	(void)wake;
	spi_model_pass(1000000);
}

/* The converter's lines are on the bus of I2C, which the picture leaves alone. */
void
smlm_tdeck_converter_off(void)
{
}

/* A pad that is none of the controller's three. */
static bool
drive(uint32_t pin, bool high)
{
	if (pin != SUPPLY && pin != RADIO && pin != COMMAND && pin != LIGHT)
		return (false);
	board.pads[pin] = high ? HIGH : LOW;
	return (true);
}

/* ---- the wires, and the screen's chip at them ---- */

/*
 * The next byte goes, if one is to.  Whoever has its select low hears it, so the two parts
 * beside the screen are held off at each one.
 */
static bool
clock_byte(void)
{
	if (!spi_model_byte())
		return (false);
	CHECK(board.wire.selects[1] == SPI_HIGH && "the card is held off");
	CHECK(board.pads[RADIO] == HIGH && "the radio is held off");
	CHECK(board.wire.selects[0] == SPI_LOW && board.wire.breach == SPI_WIRE_HOLDS);
	CHECK(board.pads[COMMAND] != FLOATS && board.pads[SUPPLY] == HIGH);
	st7789_byte(&board.chip, board.pads[COMMAND] == HIGH,
	    board.wire.under_way.sent[board.wire.under_way.count - 1]);
	board.bytes++;
	return (true);
}

/*
 * A dot as the eyes have it: the board is held with the first column of the chip's memory
 * at the bottom, and its glass shows each color as the opposite of the one that it is given.
 */
static uint32_t
dot_at(uint32_t x, uint32_t y)
{
	return (st7789_seen(&board.chip, x, HEIGHT - 1 - y) ^ UINT16_MAX);
}

/* How many dots of a field have a color. */
static uint32_t
count_of(uint32_t color, uint32_t left, uint32_t top, uint32_t width, uint32_t height)
{
	uint32_t count = 0;

	for (uint32_t i = 0; i < width * height; i++)
		count += dot_at(left + i % width, top + i / width) == color;
	return (count);
}

static void
write_picture(const char *path)
{
	FILE *file = fopen(path, "wb");

	CHECK(file != NULL);
	fprintf(file, "P6 %d %d 255\n", WIDTH, HEIGHT);
	for (uint32_t i = 0; i < WIDTH * HEIGHT; i++) {
		const uint32_t dot = dot_at(i % WIDTH, i / WIDTH);

		fputc((int)((dot >> 11) * 255 / 31), file);
		fputc((int)((dot >> 5 & 0x3f) * 255 / 63), file);
		fputc((int)((dot & 0x1f) * 255 / 31), file);
	}
	CHECK(fclose(file) == 0);
}

/* ---- the program ---- */

static smlm_err
load(const char *path, smlm_engine_t **engine)
{
	static const uint32_t selects[SPI_PARTS] = { SCREEN, CARD };
	const smlm_arena_t arena = { .base = arena_bytes, .bytes = sizeof(arena_bytes),
	    .memory_class = SMLM_MEMORY_NORMAL };
	smlm_image_t loaded = { .bytes = image };
	smlm_config_t config;
	FILE *file = fopen(path, "rb");

	CHECK(file != NULL);
	loaded.size = (uint32_t)fread(image, 1, sizeof(image), file);
	CHECK(loaded.size > 0 && loaded.size < sizeof(image));
	fclose(file);
	memset(&board, 0, sizeof(board));
	board.wire = (smlm_spi_wire_t){ .select_time = SELECT_NS,
	    .rates = { 40000000, 0 }, .ready = smlm_zephyr_spi_ready };
	st7789_power_on(&board.chip);
	spi_model_reset(&board.wire, selects);
	spi_model.other_pad = drive;
	smlm_zephyr_start_parts();
	CHECK(smlm_ready_config(sizeof(arena_bytes), smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_board, &config));
	CHECK(smlm_zephyr_init(engine, &arena, 1, &config,
	    SMLM_ZEPHYR_CHANCE_STATED) == SMLM_OK);
	return (smlm_ready_load(*engine, &loaded));
}

/* No program has a pad any more: the light is off, and each select is as at the start. */
static void
give_up(smlm_engine_t *engine)
{
	smlm_reset_devices(engine);
	smlm_zephyr_quiesce();
	while (spi_model_interrupt() || clock_byte())
		;
	CHECK(smlm_zephyr_quiet());
	CHECK(board.pads[LIGHT] == LOW && board.pads[RADIO] == HIGH);
	CHECK(smlm_spi_wire_rests(&board.wire) && board.wire.breach == SPI_WIRE_HOLDS);
}

/* What the app says for the first time, or false. */
static bool
take_text(smlm_engine_t *engine, char said[SAID_BYTES])
{
	const smlm_app_id_t app = { .number = 1 };
	smlm_text_item_t item;

	if (!smlm_text_next(engine, app, &item) || item.kind != SMLM_TEXT_RECORD)
		return (false);
	CHECK(item.first_bytes < SAID_BYTES && item.second_bytes == 0);
	memcpy(said, item.first, item.first_bytes);
	said[item.first_bytes] = '\0';
	return (true);
}

/*
 * The screen is dark until the whole picture is there: the light's pad is low, or let go, which
 * the light's driver takes for low.  Then each corner has its color, by
 * which a wrong turn, wrong colors and a wrong place would be seen, and each line has dots
 * of its own colors and no other.
 */
static void
test_picture(const char *path, const char *shown)
{
	static const struct {
		uint32_t	left, top, width, height, ink, paper;
	} lines[] = {
		{ 48, 12, 24, 16, WHITE, BLACK },
		{ WIDTH - 48 - 40, 12, 40, 16, WHITE, BLACK },
		{ 48, HEIGHT - 28, 32, 16, WHITE, BLACK },
		{ WIDTH - 48 - 40, HEIGHT - 28, 40, 16, WHITE, BLACK },
		{ 60, 48, 41 * 5, 8, WHITE, BLACK },
		{ 60, 64, 22 * 8, 16, YELLOW, BLUE },
		{ 60, 88, 10 * 16, 32, WHITE, BLACK },
		{ 60, 128, 5 * 32, 64, WHITE, BLACK },
	};
	const uint32_t bottom = HEIGHT - SIDE, right = WIDTH - SIDE;
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;
	uint32_t dots = 4 * SIDE * SIDE;
	uint64_t wake;

	CHECK(load(path, &engine) == SMLM_OK);
	while (!take_text(engine, said)) {
		wake = smlm_run(engine, GRANT, SMLM_NEVER).wake;
		CHECK(smlm_zephyr_now() < LAST_TICK);
		if (spi_model_interrupt())
			continue;
		if (clock_byte())
			CHECK(board.pads[LIGHT] != HIGH && "dark until the picture is there");
		else if (wake > smlm_zephyr_now())
			spi_model_pass(1000000);
	}
	CHECK(strcmp(said, "the picture is there") == 0);
	CHECK(board.pads[LIGHT] == HIGH && st7789_shows(&board.chip));
	if (shown != NULL)
		write_picture(shown);
	CHECK(count_of(RED, 0, 0, SIDE, SIDE) == SIDE * SIDE);
	CHECK(count_of(GREEN, right, 0, SIDE, SIDE) == SIDE * SIDE);
	CHECK(count_of(BLUE, 0, bottom, SIDE, SIDE) == SIDE * SIDE);
	CHECK(count_of(WHITE, right, bottom, SIDE, SIDE) == SIDE * SIDE);
	for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
		const uint32_t all = lines[i].width * lines[i].height;
		const uint32_t ink = count_of(lines[i].ink, lines[i].left, lines[i].top,
		    lines[i].width, lines[i].height);

		CHECK(ink > all / 16 && ink < all / 2);
		CHECK(ink + count_of(lines[i].paper, lines[i].left, lines[i].top,
		    lines[i].width, lines[i].height) == all);
		dots += lines[i].paper == BLACK ? ink : all;
	}
	CHECK(count_of(BLACK, 0, 0, WIDTH, HEIGHT) == WIDTH * HEIGHT - dots);
	printf("the picture: %u bytes to the screen, %u ms\n", board.bytes,
	    (uint32_t)(smlm_zephyr_now() * 1000 / smlm_zephyr_tick_hz));
	give_up(engine);
}

/* The screen's select is a part's, and no program holds it by itself. */
static void
test_driven(const char *path)
{
	smlm_engine_t *engine;

	CHECK(load(path, &engine) != SMLM_OK);
	give_up(engine);
	puts("no select as an output");
}

int
main(int argc, char *argv[])
{
	CHECK(argc == 3 || argc == 4);
	test_picture(argv[1], argv[3]);
	test_driven(argv[2]);
	return (EXIT_SUCCESS);
}
