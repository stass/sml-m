/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Loads an app that asks a board's table for entries, for the table's tests: any that
 * are stated (smlm_load_needs), or two at once (smlm_load_two).  The table is BOARD,
 * smlm_board unless a test that has several names another.
 */

#ifndef SMLM_LOAD_TWO_H
#define	SMLM_LOAD_TWO_H

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "color_led.h"
#include "container_samples.h"
#include "defs.h"
#include "input.h"
#include "pins.h"
#include "refusal_text.h"
#include "smlm_kind_I2c_device.h"
#include "smlm_kind_Samples_input.h"
#include "unit.h"

#ifndef BOARD
#define	BOARD	smlm_board
#endif

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

/*
 * Loads an app that asks for what the count of needs state, each of the kind of its
 * number, on an engine of its own, and says what it answers; line has the refusal, if
 * there is one.
 */
static smlm_err
smlm_load_needs(smlm_unit_t *unit, smlm_sample_need_t needs[],
    const uint32_t kinds[], uint32_t count, char line[], size_t size)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	static const smlm_port_t times = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	static const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };
	const smlm_config_t with = { .apps = 1, .normal_bytes = 1u << 15,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &BOARD };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = count };
	const smlm_refusal_words_t words = { .kinds = smlm_kinds_table,
	    .board = &BOARD, .app = "lamp" };
	uint8_t image[SMLM_SAMPLE_MAX];
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };
	smlm_asm_t code = { .size = 0 };
	smlm_health_report_t report;
	smlm_engine_t *engine;
	size_t bytes;
	smlm_err err;

	line[0] = 0;
	for (uint32_t i = 0; i < count; i++) {
		const smlm_kind_t *const kind = &smlm_kinds_table[kinds[i]];

		memcpy(needs[i].kind, kind->identification,
		    sizeof(needs[i].kind));
		/* The last in the order of names, release but for a bus. */
		needs[i].end = (uint8_t)kind->end_count;
		needs[i].value_count = kind->parameter_count;
	}
	smlm_op_ret(&code, 0, 0);
	bytes = smlm_sample_devices_app(code.bytes, smlm_asm_finish(&code), table,
	    sizeof(table), &class, 1, needs, image);
	if (bytes == 0 || smlm_size_arenas(&arena, 1, &with) != SMLM_OK) {
		smlm_unit_fail(unit, __FILE__, __LINE__, "an engine's size");
		return (SMLM_ERR_APPS);
	}
	arena.base = smlm_unit_alloc(arena.bytes);
	err = smlm_init(&engine, &arena, 1, &with, &times);
	if (err == SMLM_OK)
		err = smlm_load(engine, &(smlm_image_t){ .bytes = image,
		    .size = bytes }, &any, NULL);
	if (err != SMLM_OK) {
		smlm_health(engine, &report);
		smlm_refusal_put(&report.refusal, &words, line, size);
	}
	free(arena.base);
	return (err);
}

/* An app that asks for two entries; a strip of it has one pixel. */
static smlm_err
smlm_load_two(smlm_unit_t *unit, uint32_t kind, const char *first, uint32_t other,
    const char *second, char line[], size_t size)
{
	/* The kinds of these with parameters: an input, a part of a bus, a strip, a
	 * microphone. */
	static const int64_t pull[] = { SMLM_KINDS_WORD_Pin_input_pull_up };
	static const int64_t parts[][SMLM_KINDS_PARAMETERS_I2c_device] = {
		{ 0x48, SMLM_KINDS_DEFAULT_I2c_device_speed },
		{ 0x68, SMLM_KINDS_DEFAULT_I2c_device_speed } };
	static const int64_t strip[] = {
		[SMLM_KINDS_PARAMETER_ColorLed_strip_order] =
		    SMLM_KINDS_WORD_ColorLed_strip_order_grb,
		[SMLM_KINDS_PARAMETER_ColorLed_strip_pixels] = 1 };
	static const int64_t codec[] = { SMLM_KINDS_DEFAULT_Samples_input_codec };
	const uint32_t kinds[] = { kind, other };
	smlm_sample_need_t needs[] = {
		{ .field = "red", .asked = first },
		{ .field = "blue", .asked = second } };

	for (uint32_t i = 0; i < sizeof(needs) / sizeof(needs[0]); i++)
		needs[i].values = kinds[i] == SMLM_KINDS_KIND_ColorLed_strip ?
		    strip : kinds[i] == SMLM_KINDS_KIND_I2c_device ? parts[i] :
		    kinds[i] == SMLM_KINDS_KIND_Samples_input ? codec : pull;
	return (smlm_load_needs(unit, needs, kinds, 2, line, size));
}

#endif /* !SMLM_LOAD_TWO_H */
