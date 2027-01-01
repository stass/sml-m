/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A tone from the T-Deck's loudspeaker, from the program's image over the board's table and
 * the driver of sound to the chip's I2S unit, over a model of that and of its DMA:
 *
 *     test_tdeck_speaker TONE
 *
 * TONE plays 440 hertz for a second three times, each twice as loud as the one before.  Then it
 * is loaded again and given up in the middle of a tone, and its memory is another's.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp32s3_i2s_model.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_port.h"
#include "smlm_zephyr_ready.h"
#include "start.h"

#define	CHECK(condition)	check((condition), #condition, __LINE__)

enum { CLOCK = 7, WORD = 5, DATA = 6 };
enum { IMAGE_BYTES = 65536, ARENA_BYTES = 128 * 1024, GRANT = 2000, TONES = 3, SECOND = 16000,
	RUN = 128, LAST_FRAME = 12 * SECOND };

/* The tones' levels, each by the law, and the last as the board holds it. */
static const int32_t tones[TONES] = { 1980, 4092, 8192 };

alignas(8) static uint8_t image[IMAGE_BYTES];
alignas(16) static uint8_t arena_bytes[ARENA_BYTES];

static void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "line %d, frame %u: %s\n", line, (unsigned)i2s_model.now, text);
	exit(EXIT_FAILURE);
}

/* ---- the port under the engine: the test looks at the engine's wake itself ---- */

void		smlm_zephyr_alarm(uint64_t at)		{ (void)at; }
bool		smlm_zephyr_alarm_set(void)		{ return (false); }
void		smlm_zephyr_doorbell_ring(void)		{ }
bool		smlm_zephyr_pin_high(uint32_t pin)	{ (void)pin; return (true); }
void		smlm_zephyr_pin_forget(uint32_t pin)	{ (void)pin; }

void
smlm_zephyr_pin_ask(uint32_t pin, bool high)
{
	(void)pin;
	(void)high;
}

void
smlm_zephyr_pin_claim(uint32_t pin, bool up, bool down)
{
	(void)pin;
	(void)up;
	(void)down;
}

/* ---- the program ---- */

static smlm_engine_t *
load(const char *path)
{
	const smlm_arena_t arena = { .base = arena_bytes, .bytes = sizeof(arena_bytes),
	    .memory_class = SMLM_MEMORY_NORMAL };
	smlm_image_t loaded = { .bytes = image };
	smlm_config_t config;
	smlm_engine_t *engine;
	FILE *file = fopen(path, "rb");

	CHECK(file != NULL);
	loaded.size = (uint32_t)fread(image, 1, sizeof(image), file);
	CHECK(loaded.size > 0 && loaded.size < sizeof(image));
	fclose(file);
	i2s_model_reset(true, I2S_MODEL_MOST_QUEUES, arena_bytes, sizeof(arena_bytes));
	CHECK(smlm_ready_config(sizeof(arena_bytes), smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_board, &config));
	CHECK(smlm_zephyr_init(&engine, &arena, 1, &config, SMLM_ZEPHYR_CHANCE_STATED) ==
	    SMLM_OK);
	CHECK(smlm_ready_load(engine, &loaded) == SMLM_OK);
	return (engine);
}

/* A pass of the engine and a frame's time; whether the program is at its end. */
static bool
pass(smlm_engine_t *engine)
{
	const uint64_t wake = smlm_run(engine, GRANT, SMLM_NEVER).wake;

	i2s_model_frame();
	(void)i2s_model_serve();
	CHECK(!smlm_zephyr_speaker_stands());
	return (wake == SMLM_NEVER && !i2s_model_clocks());
}

static bool
is_low(void)
{
	return (i2s_model_pad(CLOCK) == I2S_PAD_LOW && i2s_model_pad(WORD) == I2S_PAD_LOW &&
	    i2s_model_pad(DATA) == I2S_PAD_LOW);
}

/* Each tone is a second of its two levels and nothing else but the way there and back. */
static void
test_tones(const char *path)
{
	smlm_engine_t *const engine = load(path);
	uint32_t at = 0, edges;

	CHECK(i2s_model_pad(CLOCK) == I2S_PAD_FLOATS);
	while (!pass(engine))
		CHECK(i2s_model.now < LAST_FRAME);
	CHECK(is_low() && smlm_zephyr_i2s_stopped() && !i2s_model_reads());
	CHECK(i2s_model.begun == TONES && i2s_model.dropped == 0);
	for (uint32_t i = 0; i < TONES; i++) {
		uint32_t first;

		while (at < i2s_model.count && (int16_t)i2s_model.heard[at] != tones[i])
			at++;
		first = at;
		for (edges = 0; at - first < SECOND; at++) {
			const int32_t level = (int16_t)i2s_model.heard[at];

			CHECK(level == tones[i] || level == -tones[i]);
			edges += at > first && i2s_model.heard[at] != i2s_model.heard[at - 1];
		}
		CHECK(edges == 2 * 440 - 1);
	}
	printf("three tones of 440 hertz, %u frames\n", i2s_model.count);
	smlm_reset_devices(engine);
	smlm_zephyr_quiesce();
	CHECK(smlm_zephyr_quiet());
}

/* No engine has the arena before the last of the sound is read from it. */
static void
test_given_up(const char *path)
{
	smlm_engine_t *const engine = load(path);
	uint32_t frames = 0;

	while (i2s_model.count < SECOND / 2)
		(void)pass(engine);
	smlm_reset_devices(engine);
	smlm_zephyr_quiesce();
	CHECK(!smlm_zephyr_quiet());
	for (; !smlm_zephyr_quiet(); frames++) {
		CHECK(frames < SECOND);
		i2s_model_frame();
		(void)i2s_model_serve();
	}
	CHECK(is_low() && !i2s_model_reads());
	i2s_model.to = i2s_model.from;
	memset(arena_bytes, 0xa5, sizeof(arena_bytes));
	for (uint32_t i = 0; i < 4 * RUN; i++)
		i2s_model_frame();
	CHECK(is_low() && !i2s_model_reads() && !i2s_model_serve());
	printf("given up in a tone: %u frames until the memory was free\n", frames);
}

int
main(int argc, char *argv[])
{
	CHECK(argc == 2);
	test_tones(argv[1]);
	test_given_up(argv[1]);
	return (EXIT_SUCCESS);
}
