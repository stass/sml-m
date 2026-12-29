/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Programs on the T-Deck's bus INTERNAL, from their images to the chip's I2C controller, over
 * a model of that and a keyboard that this test plays:
 *
 *     test_tdeck_keyboard KEYS UPDATE MICROPHONES
 *
 * KEYS says each key; UPDATE tries to send the frame that would open an update of the
 * keyboard's firmware; and MICROPHONES asks for another part of the bus.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "i2c_model.h"
#include "input.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "start.h"

#define	CHECK(condition)	check((condition), #condition, __LINE__)

enum {
	KEYBOARD = 0x55,
	IMAGE_BYTES = 65536,
	ARENA_BYTES = 128 * 1024,
	SAID_BYTES = 1024,
	GRANT = 100000,
	/* When the keyboard has read its keys for the first time, in ticks: 600 ms. */
	STARTED = 19661,
	/* What a test lasts at most: ten seconds. */
	LAST_TICK = 327680,
	WRITES = 16,
};

alignas(8) static uint8_t image[IMAGE_BYTES];
alignas(16) static uint8_t arena_bytes[ARENA_BYTES];

/* The keyboard: what is typed, a zero being no key, and what was written to it. */
static struct {
	const char	*typed;
	size_t		 count;
	uint64_t	 from;		/* it answers from then on */
	size_t		 asked;
	uint32_t	 refused;
	uint8_t		 written[WRITES];
	size_t		 written_bytes;
	uint32_t	 writes;
} keyboard;

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d: %s\n", line, text);
	exit(EXIT_FAILURE);
}

/* The test looks at the engine's wake itself, and no program of it has a pin. */
void		smlm_zephyr_alarm(uint64_t at)		{ (void)at; }
bool		smlm_zephyr_alarm_set(void)		{ return (false); }
void		smlm_pin_release(uint32_t pin)		{ (void)pin; }

void
smlm_pin_drive(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_input_claim(uint32_t pin, uint32_t pull)
{
	(void)pin;
	(void)pull;
}

bool		smlm_input_level(uint32_t pin)	{ (void)pin; return (true); }
void		smlm_input_forget(uint32_t pin)	{ (void)pin; }

void
smlm_input_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

/* An exchange that is on the wire has its end from the keyboard. */
static void
answer(void)
{
	smlm_i2c_wire_t wire;
	uint8_t key = 0;

	if (!i2c_model_at_work(0, &wire))
		return;
	CHECK(wire.address == KEYBOARD);
	if (i2c_model_now() < keyboard.from) {
		keyboard.refused++;
		i2c_model_break(0, I2C_NO_PART, &key, 0);
		return;
	}
	if (wire.count > 0) {
		CHECK(keyboard.written_bytes + wire.count <= WRITES && wire.wanted == 0);
		memcpy(keyboard.written + keyboard.written_bytes, wire.bytes, wire.count);
		keyboard.written_bytes += wire.count;
		keyboard.writes++;
	} else {
		CHECK(wire.wanted == 1);
		if (keyboard.asked < keyboard.count)
			key = (uint8_t)keyboard.typed[keyboard.asked];
		keyboard.asked++;
	}
	i2c_model_whole(0, &key);
}

/* What the app says goes behind what was said, a line each. */
static void
take_text(smlm_engine_t *engine, char said[SAID_BYTES])
{
	const smlm_app_id_t app = { .number = 1 };
	smlm_text_item_t item;
	size_t at = strlen(said);

	while (smlm_text_next(engine, app, &item) && item.kind == SMLM_TEXT_RECORD) {
		CHECK(at + item.first_bytes + item.second_bytes + 2 <= SAID_BYTES);
		memcpy(said + at, item.first, item.first_bytes);
		at += item.first_bytes;
		if (item.second_bytes > 0)
			memcpy(said + at, item.second, item.second_bytes);
		at += item.second_bytes;
		said[at++] = '\n';
		said[at] = '\0';
		CHECK(smlm_text_release(engine, app, item.number + 1));
	}
}

static smlm_err
load(const char *path, smlm_engine_t **engine)
{
	const smlm_arena_t arena = { .base = arena_bytes, .bytes = sizeof(arena_bytes),
	    .memory_class = SMLM_MEMORY_NORMAL };
	smlm_image_t loaded = { .bytes = image };
	smlm_config_t config;
	FILE *file = fopen(path, "rb");

	CHECK(file != NULL);
	loaded.size = (uint32_t)fread(image, 1, sizeof(image), file);
	CHECK(loaded.size > 0 && loaded.size < sizeof(image));
	fclose(file);
	i2c_model_reset();
	CHECK(smlm_ready_config(sizeof(arena_bytes), smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_board, &config));
	CHECK(smlm_zephyr_init(engine, &arena, 1, &config) == SMLM_OK);
	return (smlm_ready_load(*engine, &loaded));
}

static void
give_up(smlm_engine_t *engine)
{
	smlm_reset_devices(engine);
	smlm_zephyr_quiesce();
	i2c_model_pass(i2c_model_now() + LAST_TICK);
	CHECK(smlm_zephyr_quiet());
}

/*
 * The program runs until the keyboard was asked asks times, or has what it was sent, or the
 * program is over.
 */
static void
run(smlm_engine_t *engine, size_t asks, char said[SAID_BYTES])
{
	uint64_t wake;

	while (keyboard.asked < asks) {
		wake = smlm_run(engine, GRANT, SMLM_NEVER).wake;
		take_text(engine, said);
		answer();
		if (wake == SMLM_NEVER)
			break;
		CHECK(i2c_model_now() < LAST_TICK);
		if (wake > i2c_model_now())
			i2c_model_pass(wake);
	}
}

/*
 * The keyboard answers late; then two keys, Enter, and a while with none.  One exchange
 * for each time that it was asked, and one command.
 */
static void
test_keys(const char *path)
{
	static const char typed[] = { 0, 'h', 0, 'I', '\r', 0, 0, 0 };
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;

	memset(&keyboard, 0, sizeof(keyboard));
	keyboard.typed = typed;
	keyboard.count = sizeof(typed);
	keyboard.from = STARTED;
	CHECK(load(path, &engine) == SMLM_OK);
	run(engine, sizeof(typed) + 1, said);
	CHECK(strcmp(said, "the keyboard answers: type\nkey h\nkey I\n"
	    "key number 13\n") == 0);
	CHECK(keyboard.writes == 1 && keyboard.written_bytes == 1);
	CHECK(keyboard.written[0] == 0x04);
	CHECK(wires[0].begins == keyboard.refused + keyboard.writes + keyboard.asked);
	give_up(engine);
	puts("the keys");
}

static void
test_no_keyboard(const char *path)
{
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;

	memset(&keyboard, 0, sizeof(keyboard));
	keyboard.from = UINT64_MAX;
	CHECK(load(path, &engine) == SMLM_OK);
	run(engine, 1, said);
	CHECK(strcmp(said, "no keyboard answers\n") == 0);
	give_up(engine);
	puts("no keyboard");
}

/* Of all that the program tries, its last write alone is on the wire. */
static void
test_update(const char *path)
{
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;

	memset(&keyboard, 0, sizeof(keyboard));
	CHECK(load(path, &engine) == SMLM_OK);
	run(engine, 1, said);
	CHECK(strcmp(said, "41 bytes are too many to send\n"
	    "41 bytes are too many to read\n") == 0);
	CHECK(wires[0].begins == 1 && keyboard.writes == 1);
	CHECK(keyboard.written_bytes == 2 && keyboard.written[0] == 0x01 &&
	    keyboard.written[1] == 1);
	give_up(engine);
	puts("no update");
}

static void
test_another_part(const char *path)
{
	smlm_engine_t *engine;

	CHECK(load(path, &engine) == SMLM_ERR_CATALOG);
	give_up(engine);
	puts("no other part");
}

int
main(int argc, char *argv[])
{
	CHECK(argc == 4);
	CHECK(smlm_fake_init() == 0);
	test_another_part(argv[3]);
	test_keys(argv[1]);
	test_no_keyboard(argv[1]);
	test_update(argv[2]);
	return (EXIT_SUCCESS);
}
