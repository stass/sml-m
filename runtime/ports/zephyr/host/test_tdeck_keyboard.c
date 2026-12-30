/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Programs on the T-Deck's bus INTERNAL, from their images to the chip's I2C controller, over
 * a model of that and a keyboard that this test plays:
 *
 *     test_tdeck_keyboard KEYS LINES SECONDS UPDATE MICROPHONES
 *
 * By the library of the keyboard KEYS says each key, LINES each line, and SECONDS how many
 * seconds have passed since the last key; UPDATE tries to send the frame that would open an
 * update of the keyboard's firmware; and MICROPHONES asks for another part of the bus.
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
	/* A round of its scan, in ticks: 35 ms. */
	ROUND = 1147,
	/* The looks at a keyboard with no key behind the last one, before a run is over. */
	IDLE = 3,
	/* The ticks from one look, or one command, to the next at the least: 20 ms. */
	LOOK = 655,
	/* What a start lasts that nothing answers, in ticks: two seconds. */
	START = 65536,
	/* When a keyboard answers that is found by the second start, in ticks: four seconds. */
	LATE = 131072,
	/* The rounds before the key that SECONDS counts from anew, 2.45 seconds, and those
	   behind it, 1.4 seconds. */
	QUIET_BEFORE = 70,
	QUIET_AFTER = 40,
	/* What a test lasts at most: ten seconds. */
	LAST_TICK = 327680,
	WRITES = 128,
	LONG_LINE = 90,
	KEPT_LINE = 80,
};

alignas(8) static uint8_t image[IMAGE_BYTES];
alignas(16) static uint8_t arena_bytes[ARENA_BYTES];

/*
 * The keyboard: the keys that each round of its scan finds, from its start on, and what was
 * written to it.  It holds one character: the last key of a round takes the place of one
 * that was not read, and a read takes it away.
 */
static struct {
	const char *const *rounds;
	size_t		 count;
	uint64_t	 from;		/* it answers from then on */
	size_t		 scanned;
	uint8_t		 held;
	size_t		 idle;
	size_t		 asked;
	uint32_t	 refused;
	uint32_t	 lost;		/* so many keys go with the exchange that takes them */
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

static void
scan(void)
{
	const char *keys;

	while (keyboard.scanned < keyboard.count &&
	    i2c_model_now() >= keyboard.from + (keyboard.scanned + 1) * ROUND) {
		keys = keyboard.rounds[keyboard.scanned++];
		if (keys[0] != '\0')
			keyboard.held = (uint8_t)keys[strlen(keys) - 1];
	}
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
		scan();
		key = keyboard.held;
		keyboard.held = 0;
		keyboard.asked++;
		if (keyboard.scanned == keyboard.count)
			keyboard.idle = key == 0 ? keyboard.idle + 1 : 0;
		if (key != 0 && keyboard.lost > 0) {
			keyboard.lost--;
			i2c_model_break(0, I2C_NO_PART, &key, 0);
			return;
		}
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
	CHECK(smlm_zephyr_init(engine, &arena, 1, &config,
	    SMLM_ZEPHYR_CHANCE_STATED) == SMLM_OK);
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

/* The program runs until it has asked IDLE times behind the last key, or is over. */
static void
run(smlm_engine_t *engine, char said[SAID_BYTES])
{
	uint64_t wake;

	while (keyboard.idle < IDLE) {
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

static void
keyboard_types(const char *const rounds[], size_t count, uint64_t from)
{
	memset(&keyboard, 0, sizeof(keyboard));
	keyboard.rounds = rounds;
	keyboard.count = count;
	keyboard.from = from;
}

/*
 * The program of path says the lines wanted.  It sent the command for characters so many
 * times, and nothing else.
 */
static void
says(const char *path, const char *wanted, uint32_t starts)
{
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;

	CHECK(load(path, &engine) == SMLM_OK);
	run(engine, said);
	CHECK(strcmp(said, wanted) == 0);
	CHECK(keyboard.writes == starts && keyboard.written_bytes == starts);
	for (uint32_t i = 0; i < starts; i++)
		CHECK(keyboard.written[i] == 0x04);
	CHECK(wires[0].begins == keyboard.refused + keyboard.writes + keyboard.asked);
	give_up(engine);
}

/*
 * The same of a keyboard that answers late and is typed on in these rounds.  Each look is one
 * exchange, and between two looks that find no key are 20 ms.
 */
static void
types(const char *path, const char *const rounds[], size_t count, const char *wanted,
    uint32_t starts)
{
	keyboard_types(rounds, count, STARTED);
	says(path, wanted, starts);
	CHECK(keyboard.refused > 0 && keyboard.refused <= STARTED / LOOK + 1);
	CHECK(keyboard.asked <= (i2c_model_now() - STARTED) / LOOK + 1 + count);
}

/* The keyboard's byte for a capital of a key that has no letter is passed over. */
static void
test_no_key(const char *path)
{
	static const char *const rounds[] = { "h", "\xe0", "i" };

	types(path, rounds, sizeof(rounds) / sizeof(*rounds), "h\ni\n", 3);
	puts("no key");
}

/* A key that goes with its exchange is lost, and the next one is there behind a start. */
static void
test_lost_key(const char *path)
{
	static const char *const rounds[] = { "h", "i", "j" };

	keyboard_types(rounds, sizeof(rounds) / sizeof(*rounds), 0);
	keyboard.lost = 1;
	says(path, "the keyboard does not answer: switch the board off and on\nj\n", 3);
	puts("a lost key");
}

static void
test_keys(const char *path)
{
	static const char *const rounds[] = { "h", "", "I", "\r" };

	types(path, rounds, sizeof(rounds) / sizeof(*rounds), "h\nI\n\r\n", 4);
	puts("the keys");
}

/*
 * Of two keys in one round the later arrives.  The key that deletes takes the last character
 * of the line, if there is one, and a key that is no character none.
 */
static void
test_lines(const char *path)
{
	static const char *const rounds[] = { "h", "i", "\r", "a", "xb", "\r", "\b", "c", "\f", "d",
	    "\b", "\r", "\r" };

	types(path, rounds, sizeof(rounds) / sizeof(*rounds),
	    "type something, then press Enter\nhi\nab\nc\n\n", 14);
	puts("the lines");
}

/* Of a line of more than eighty keys the first eighty are kept. */
static void
test_long_line(const char *path)
{
	static const char *const digits[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
	const char *rounds[LONG_LINE + 1];
	char wanted[SAID_BYTES] = "type something, then press Enter\n";

	for (size_t i = 0; i < LONG_LINE; i++) {
		rounds[i] = digits[i % (sizeof(digits) / sizeof(*digits))];
		if (i < KEPT_LINE)
			strcat(wanted, rounds[i]);
	}
	rounds[LONG_LINE] = "\r";
	strcat(wanted, "\n");
	types(path, rounds, sizeof(rounds) / sizeof(*rounds), wanted, LONG_LINE + 2);
	puts("a long line");
}

/* A look sends nothing, so a program that reads for itself starts the keyboard once. */
static void
test_seconds(const char *path)
{
	const char *rounds[QUIET_BEFORE + 1 + QUIET_AFTER];

	for (size_t i = 0; i < sizeof(rounds) / sizeof(*rounds); i++)
		rounds[i] = i == QUIET_BEFORE ? "h" : "";
	types(path, rounds, sizeof(rounds) / sizeof(*rounds), "1\n2\n1\n", 1);
	puts("the seconds");
}

/* A keyboard that is silent for longer than a start asks: one line, and then the key. */
static void
test_late_keyboard(const char *path, const char *wanted)
{
	static const char *const rounds[] = { "h", "\r" };

	keyboard_types(rounds, sizeof(rounds) / sizeof(*rounds), LATE);
	says(path, wanted, 3);
	CHECK(keyboard.refused <= LATE / LOOK + 1);
	puts("a late keyboard");
}

static void
test_no_keyboard(const char *path)
{
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;

	keyboard_types(NULL, 0, UINT64_MAX);
	CHECK(load(path, &engine) == SMLM_OK);
	run(engine, said);
	CHECK(strcmp(said, "the keyboard does not answer: switch the board off and on\n") == 0);
	CHECK(i2c_model_now() >= START && i2c_model_now() < START + START / 2);
	CHECK(keyboard.refused <= i2c_model_now() / LOOK + 1);
	give_up(engine);
	puts("no keyboard");
}

/* Of all that the program tries, its last write alone is on the wire. */
static void
test_update(const char *path)
{
	char said[SAID_BYTES] = "";
	smlm_engine_t *engine;

	keyboard_types(NULL, 0, 0);
	CHECK(load(path, &engine) == SMLM_OK);
	run(engine, said);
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
	static const char silent[] = "the keyboard does not answer: switch the board off and on\n";
	char wanted[SAID_BYTES];

	CHECK(argc == 6);
	CHECK(smlm_fake_init() == 0);
	test_another_part(argv[5]);
	test_keys(argv[1]);
	test_no_key(argv[1]);
	test_lost_key(argv[1]);
	test_lines(argv[2]);
	test_long_line(argv[2]);
	test_seconds(argv[3]);
	snprintf(wanted, sizeof(wanted), "%sh\n\r\n", silent);
	test_late_keyboard(argv[1], wanted);
	snprintf(wanted, sizeof(wanted), "type something, then press Enter\n%sh\n", silent);
	test_late_keyboard(argv[2], wanted);
	test_no_keyboard(argv[3]);
	test_update(argv[4]);
	return (EXIT_SUCCESS);
}
