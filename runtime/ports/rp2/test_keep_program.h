/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the board tests of kept values (test_keep_board.c) and of kept rows
 * (test_rows_board.c) share: the program that runs beside the operations, an image in flash
 * that keeps a strip of color LEDs at work, whose frames the DMA carries; the engine that
 * runs it; and a line with a number.  Each of the two tests is one file, which includes
 * this once.
 */

#ifndef SMLM_RP2_TEST_KEEP_PROGRAM_H
#define	SMLM_RP2_TEST_KEEP_PROGRAM_H

#include <stdint.h>
#include <string.h>

#include "chance.h"
#include "rp2.h"
#include "smlm_kinds.h"
#include "start.h"

extern const smlm_board_t smlm_board;

[[gnu::section(".images"), gnu::aligned(8)]] static const uint8_t program[] = {
#embed "rainbow.img"
};

static void
say(const char *what, uint32_t number)
{
	char line[64], digits[10];
	size_t at = strlen(what), count = 0;

	memcpy(line, what, at);
	line[at++] = ' ';
	do
		digits[count++] = (char)('0' + number % 10);
	while ((number /= 10) != 0);
	while (count > 0)
		line[at++] = digits[--count];
	line[at] = '\0';
	smlm_rp2_run_out(line);
}

static uint32_t
greater(uint32_t a, uint32_t b)
{
	return (a > b ? a : b);
}

static smlm_engine_t *
engine_of_the_program(void)
{
	const smlm_image_t image = { .bytes = program, .size = sizeof(program) };
	const smlm_arena_t arena = smlm_rp2_arena();
	smlm_engine_t *engine;
	smlm_config_t config;

	if (!smlm_ready_config(arena.bytes, smlm_kinds_table, SMLM_KINDS_COUNT,
	    &smlm_board, &config) || smlm_rp2_init_in(&engine, &arena, &config,
	    smlm_rp2_chance()) != SMLM_OK || smlm_ready_load(engine, &image) !=
	    SMLM_OK)
		return (NULL);
	return (engine);
}

/* What is wrong with the program behind it all, or NULL. */
static const char *
fault_of_the_program(smlm_engine_t *engine)
{
	smlm_process_health_t health;

	return (smlm_health_process(engine, (smlm_app_id_t){ 1 }, 0, &health) &&
	    health.faults == 0 ? NULL : "the program has failed");
}

#endif /* !SMLM_RP2_TEST_KEEP_PROGRAM_H */
