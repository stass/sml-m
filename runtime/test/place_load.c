/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the lines of a project file take of an arena: place_load.h. */

#include <stdlib.h>
#include <string.h>

#include "assembly.h"
#include "bound.h"
#include "defs.h"
#include "engine.h"
#include "place_load.h"
#include "smlm_image.h"
#include "smlm_kinds.h"

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t at SMLM_UNUSED)
{
}

void
smlm_place_open(smlm_unit_t *unit, smlm_place_host_t *h,
    const smlm_board_t *board)
{
	static const smlm_port_t port = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	smlm_config_t cfg = { .apps = 1, .normal_bytes = 1 << 15,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h->normal = smlm_unit_alloc(arena.bytes);
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
	h->bytes = arena.bytes;
}

void
smlm_place_load(smlm_unit_t *unit, smlm_place_host_t *h,
    const smlm_place_lines_t *lines, uint32_t count)
{
	/* One function at 0, of the last slot 15. */
	static const uint8_t table[] = { 0, 0, 0, 15 };
	static uint8_t image[SMLM_SAMPLE_MAX];
	const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };
	const smlm_class_t class = { .stack_bytes = 64, .heap_space_bytes = 64,
	    SMLM_STARTS(1), .needs = count };
	smlm_sample_need_t needs[PLACE_LINES_MOST];
	smlm_asm_t code = { .size = 0 };
	const uint8_t *free_from;
	size_t code_bytes, size;

	SMLM_CHECK(unit, count <= PLACE_LINES_MOST);
	for (uint32_t i = 0; i < count; i++) {
		needs[i] = lines->needs[i];
		memcpy(needs[i].kind,
		    smlm_kinds_table[lines->kinds[i]].identification,
		    sizeof(needs[i].kind));
	}
	smlm_op_ret(&code, 0, 0);
	code_bytes = smlm_asm_finish(&code);
	if (count == 0)
		size = smlm_sample_app(code.bytes, code_bytes, table,
		    sizeof(table), &class, 1, image);
	else
		size = smlm_sample_devices_app(code.bytes, code_bytes, table,
		    sizeof(table), &class, 1, needs, image);
	SMLM_CHECK(unit, size != 0);
	SMLM_CHECK_EQ(unit, smlm_load(h->e, &(smlm_image_t){ .bytes = image,
	    .size = size }, &any, NULL), SMLM_OK);
	free_from = smlm_engine_lend(h->e, SMLM_ARENA_ALIGN);
	h->taken = (size_t)(free_from - h->normal);
}

/* The bytes that an app of the first count of the lines leaves taken. */
static size_t
taken_by(smlm_unit_t *unit, const smlm_board_t *board,
    const smlm_place_lines_t *lines, uint32_t count)
{
	smlm_place_host_t h = { .taken = 0 };

	smlm_place_open(unit, &h, board);
	smlm_place_load(unit, &h, lines, count);
	free(h.normal);
	return (h.taken);
}

void
smlm_place_unnamed_is_free(smlm_unit_t *unit, const smlm_board_t *with,
    const smlm_board_t *without, const smlm_place_lines_t *lines)
{
	smlm_place_host_t h, plain;

	smlm_place_open(unit, &h, with);
	smlm_place_open(unit, &plain, without);
	SMLM_CHECK(unit, h.bytes == plain.bytes);
	free(h.normal);
	free(plain.normal);
	for (uint32_t count = 0; count <= 1; count++)
		SMLM_CHECK(unit, taken_by(unit, with, lines, count) ==
		    taken_by(unit, without, lines, count));
}

void
smlm_place_each_takes_one(smlm_unit_t *unit, const smlm_board_t *board,
    const smlm_place_lines_t *lines, uint32_t count, uint32_t parameters,
    size_t state)
{
	const size_t place = (state + SMLM_ARENA_ALIGN - 1) /
	    SMLM_ARENA_ALIGN * SMLM_ARENA_ALIGN;
	const size_t device = sizeof(smlm_held_t) +
	    parameters * sizeof(int64_t) + place + 2 * sizeof(void *);

	for (uint32_t named = 2; named <= count; named++)
		SMLM_CHECK(unit, taken_by(unit, board, lines, named) -
		    taken_by(unit, board, lines, named - 1) == device);
}
