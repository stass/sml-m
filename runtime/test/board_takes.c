/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * board_takes_BOARD IMAGE...
 *
 * Loads each image into an engine of its own over the table of the board that this is
 * built with, and starts none: what a program's project file asks for is found in the
 * table, is free and bears the parameters asked, or the load is refused.  The arena is of
 * SMLM_ARENA_BYTES, where the build states those of the board's ready-made firmware, and
 * otherwise of 256 KiB, which hold no program to the board's memory.
 *
 * Exits 1 at the first image that is refused, and says whether the board has no such
 * entry or too little memory, or else the error of smlm_load() and the rule, as numbers of
 * smlmicro.h, with the need; or that is unreadable.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "defs.h"
#include "file_sink.h"
#include "pins.h"
#include "section_file.h"
#include "smlm_kinds.h"
#include "smlmicro.h"

#ifndef SMLM_ARENA_BYTES
#define	SMLM_ARENA_BYTES	(1 << 18)
#endif

static const char tool[] = "board_takes";

/* ---- the port, of which a load uses the clock ---- */

static uint64_t
now(void *ctx SMLM_UNUSED)
{
	return (0);
}

static void
alarm_at(void *ctx SMLM_UNUSED, uint64_t time SMLM_UNUSED)
{
}

/* ---- the load ---- */

static bool
board_takes(untrusted_text_t path, const section_file_t *image)
{
	static const smlm_port_t port = { .now = now, .alarm = alarm_at,
	    .tick_hz = 1000000 };
	static const smlm_policy_t any = { .entry_count = SMLM_EVERY_ENTRY };
	smlm_config_t with = { .apps = 1,
	    .kinds = smlm_kinds_table, .kind_count = SMLM_KINDS_COUNT,
	    .board = &smlm_board };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };
	smlm_health_report_t report;
	smlm_engine_t *engine;
	smlm_app_id_t app;
	smlm_err error;

	/* What the engine's tables leave is the program's. */
	if (smlm_size_arenas(&arena, 1, &with) != SMLM_OK ||
	    arena.bytes >= SMLM_ARENA_BYTES)
		abort();
	with.normal_bytes = SMLM_ARENA_BYTES - (uint32_t)arena.bytes;
	arena.bytes = SMLM_ARENA_BYTES;
	arena.base = calloc(1, arena.bytes);
	if (arena.base == NULL ||
	    smlm_init(&engine, &arena, 1, &with, &port) != SMLM_OK)
		abort();
	error = smlm_load(engine, &(smlm_image_t){ .bytes = image->bytes,
	    .size = image->size }, &any, &app);
	if (error != SMLM_OK) {
		smlm_health(engine, &report);
		fprintf(stderr, "%s: ", tool);
		put_untrusted(stderr, path);
		if (report.refusal.rule == SMLM_RULE_REQUEST_FINDS_NO_ENTRY)
			fprintf(stderr, ": need %u: no such entry\n",
			    (unsigned)report.refusal.need);
		else if (report.refusal.rule == SMLM_RULE_UNIT_CHECK_REFUSED)
			fprintf(stderr, ": need %u: a unit's check refuses it\n",
			    (unsigned)report.refusal.need);
		else if (error == SMLM_ERR_MEMORY)
			fprintf(stderr, ": too little memory\n");
		else
			fprintf(stderr, ": need %u: error %u, rule %u\n",
			    (unsigned)report.refusal.need, (unsigned)error,
			    (unsigned)report.refusal.rule);
	}
	free(arena.base);
	return (error == SMLM_OK);
}

int
main(int argc, char *argv[])
{
	section_file_t image;
	size_t cap;
	bool taken;

	if (argc < 2 || !image_cap(tool, &cap))
		return (EXIT_FAILURE);
	for (int i = 1; i < argc; i++) {
		if (!section_read(tool, untrusted_string(argv[i]), cap, &image))
			return (EXIT_FAILURE);
		taken = board_takes(untrusted_string(argv[i]), &image);
		free(image.bytes);
		if (!taken)
			return (EXIT_FAILURE);
	}
	return (EXIT_SUCCESS);
}
