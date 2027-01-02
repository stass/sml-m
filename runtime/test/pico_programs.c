/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Four programs, of a light that dims, of a knob, of a strip of color LEDs and of a light
 * that the chip's temperature puts on, each built from a project file with the Raspberry
 * Pi Pico's lines (device_apps/pico), over the table of the board that this test is built
 * with.  Every line finds its pad, whose waves and frames are written down here, and the
 * waves are ones that the board's chip makes by its own clock.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "analog.h"
#include "board.h"
#include "color_led_script.h"
#include "defs.h"
#include "pin.h"
#include "pwm.h"
#include "smlm_kinds.h"
#include "smlmicro.h"
#include "unit.h"

enum {
	GRANT = 10000,
	MEMORY = 1 << 17,
	PERIOD = 1000000,	/* of every wave, in nanoseconds */
	WAVES = 64,
	LED = 25, STRIP = 15, KNOB = 0,
	FADE_STEPS = 24,
	/* A frame of the rainbow, one of those of a second, and the dark one before. */
	RAINBOW_US = 20000,
	SECOND_US = 1000000,
	RAINBOW_FRAMES = SECOND_US / RAINBOW_US + 1,
	/* Past the half of 3.3 V, and short of it from a reference of 3.0 V. */
	TURNED = 2250,
	/* 27 degrees and 3 below zero, each a count of the converter; and no conversion. */
	WARM = 876, COLD = 940, NO_COUNT = UINT16_MAX,
	READINGS = 6,
};

static const uint8_t fade[] = {
#embed "fade.img"
};
static const uint8_t knob[] = {
#embed "knob.img"
};
static const uint8_t rainbow[] = {
#embed "rainbow.img"
};
static const uint8_t warm[] = {
#embed "warm.img"
};

/* ---- the port ---- */

static uint64_t clock_us;
/* The waves asked for, in their order; and the input that was claimed. */
static struct {
	uint32_t	pad, period, high;
} waves[WAVES];
static uint32_t wave_count, claimed;
/*
 * Of a strip's frames: what the first lit one has for the LED nearest to the board, and
 * every bit that any has for another LED.
 */
static uint32_t first_color, other_colors;

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (clock_us);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

void
smlm_pwm_release(void *output SMLM_UNUSED)
{
}

void
smlm_pwm_level(void *output SMLM_UNUSED, bool high SMLM_UNUSED)
{
}

bool
smlm_pwm_wave(void *output, uint32_t period, uint32_t high)
{
	smlm_rp2_wave_t wave;

	if (wave_count < WAVES) {
		waves[wave_count].pad =
		    ((const smlm_rp2_output_t *)output)->place.pad;
		waves[wave_count].period = period;
		waves[wave_count].high = high;
	}
	wave_count++;
	return (smlm_rp2_wave_of(period, high, &wave));
}

const uint32_t smlm_analog_greatest = 4095;

void
smlm_analog_claim(uint32_t input)
{
	claimed = input;
}

uint32_t
smlm_analog_count(uint32_t input, smlm_analog_scale_t scale)
{
	(void)scale;
	return (input == claimed ? TURNED : 0);
}

/* The sensor's conversions, one after the other, and the light at each. */
static const uint32_t readings[READINGS] = { WARM, COLD, WARM, NO_COUNT, WARM,
	COLD };
static bool lit[READINGS];
static uint32_t read_count;
static bool converter_on;

void
smlm_rp2_converter_on(void)
{
	converter_on = true;
}

bool
smlm_rp2_converted(uint32_t input, uint32_t *count)
{
	uint32_t reading;

	if (input != SMLM_CHIP_SENSOR_INPUT || !converter_on ||
	    read_count == READINGS)
		abort();
	lit[read_count] = smlm_posix_pin_high(LED);
	reading = readings[read_count++];
	if (reading == NO_COUNT)
		return (false);
	*count = reading;
	return (true);
}

/* ---- the programs ---- */

/* Notes the frame that was sent last. */
static void
look_at_frame(void)
{
	const smlm_color_led_script_t *const strip = &smlm_color_led_script;

	if (first_color == 0)
		first_color = strip->sent[0];
	for (uint32_t i = 1; i < strip->pixels; i++)
		other_colors |= strip->sent[i];
}

/*
 * Loads a program and runs it to its end, or for a second.  A frame is out until every
 * process waits.
 */
static void
run(smlm_unit_t *unit, const uint8_t *image, size_t bytes)
{
	static const smlm_port_t port = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	static const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };
	const smlm_config_t with = { .apps = 1, .normal_bytes = MEMORY,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &smlm_board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };
	smlm_process_health_t process;
	smlm_app_id_t app;
	smlm_engine_t *engine;
	smlm_result_t result;
	bool ended;

	clock_us = 0;
	wave_count = 0;
	claimed = UINT32_MAX;
	first_color = other_colors = 0;
	memset(&smlm_color_led_script, 0, sizeof(smlm_color_led_script));
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &with), SMLM_OK);
	arena.base = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&engine, &arena, 1, &with, &port), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_load(engine, &(smlm_image_t){ .bytes = image,
	    .size = bytes }, &any, &app), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(engine), SMLM_OK);
	do {
		result = smlm_run(engine, GRANT, SMLM_NEVER);
		ended = result.reason == SMLM_RUN_IDLE &&
		    smlm_color_led_script_end();
		if (ended)
			look_at_frame();
		if (!ended && result.reason == SMLM_RUN_IDLE &&
		    result.wake <= SECOND_US)
			clock_us = result.wake;
	} while (ended || result.reason == SMLM_RUN_GRANT ||
	    (result.reason == SMLM_RUN_IDLE && result.wake <= SECOND_US));
	SMLM_CHECK_EQ(unit, result.reason, SMLM_RUN_IDLE);
	SMLM_CHECK(unit, smlm_health_process(engine, app, 0, &process));
	SMLM_CHECK_EQ(unit, process.faults, 0);
	free(arena.base);
}

static void
check_wave(smlm_unit_t *unit, uint32_t i, uint32_t high)
{
	SMLM_CHECK_EQ(unit, waves[i].pad, LED);
	SMLM_CHECK_EQ(unit, waves[i].period, PERIOD);
	SMLM_CHECK_EQ(unit, waves[i].high, high);
}

/* The light goes up by tenths, down to dark, and up again. */
static void
test_fade(smlm_unit_t *unit)
{
	uint32_t level = 0;
	bool up = true;

	run(unit, fade, sizeof(fade));
	SMLM_CHECK_EQ(unit, wave_count, FADE_STEPS);
	for (uint32_t i = 0; i < FADE_STEPS; i++) {
		level = up ? level + 1 : level - 1;
		if (level == 0 || level == 10)
			up = !up;
		check_wave(unit, i, PERIOD / 10 * level);
	}
}

/* A knob that stands still sets the light once; and its voltage, past the half. */
static void
test_knob(smlm_unit_t *unit)
{
	run(unit, knob, sizeof(knob));
	SMLM_CHECK_EQ(unit, claimed, KNOB);
	SMLM_CHECK_EQ(unit, wave_count, 2);
	check_wave(unit, 0, PERIOD / 1000 * (TURNED * 1000 / 4095));
	check_wave(unit, 1, PERIOD);
}

/* The LED nearest to the board changes its color, and the rest stay dark. */
static void
test_rainbow(smlm_unit_t *unit)
{
	const smlm_color_led_script_t *const strip = &smlm_color_led_script;

	run(unit, rainbow, sizeof(rainbow));
	SMLM_CHECK_EQ(unit, strip->pin, STRIP);
	SMLM_CHECK_EQ(unit, strip->pixels, 30);
	SMLM_CHECK_EQ(unit, strip->starts, RAINBOW_FRAMES);
	SMLM_CHECK(unit, first_color != 0 && strip->sent[0] != 0);
	SMLM_CHECK(unit, strip->sent[0] != first_color);
	SMLM_CHECK_EQ(unit, other_colors, 0);
	SMLM_CHECK_EQ(unit, strip->forbidden, 0);
}

/* The light follows each reading, and a sensor without an answer is cold. */
static void
test_warm(smlm_unit_t *unit)
{
	run(unit, warm, sizeof(warm));
	SMLM_CHECK_EQ(unit, read_count, READINGS);
	for (uint32_t i = 1; i < READINGS; i++)
		SMLM_CHECK_EQ(unit, lit[i], readings[i - 1] == WARM);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_fade),
	SMLM_UNIT_CASE(test_knob),
	SMLM_UNIT_CASE(test_rainbow),
	SMLM_UNIT_CASE(test_warm),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
