/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "drivers.h"
#include "core.h"
#include "rp2.h"
#include "smlm_kinds.h"

/* The linker script's symbols. */
extern uint32_t smlm_rp2_drivers_start[];
extern uint32_t smlm_rp2_drivers_end[];
extern const uint32_t smlm_rp2_drivers_load[];
extern const smlm_rp2_part_t smlm_rp2_parts_start[];
extern const smlm_rp2_part_t smlm_rp2_parts_end[];

smlm_arena_t
smlm_rp2_take_drivers(uint32_t named)
{
	const smlm_rp2_row_t row = { .start = smlm_rp2_drivers_start,
	    .end = smlm_rp2_drivers_end, .load = smlm_rp2_drivers_load,
	    .parts = smlm_rp2_parts_start,
	    .count = (size_t)(smlm_rp2_parts_end - smlm_rp2_parts_start) };
	smlm_arena_t arena = smlm_rp2_arena();
	const uint32_t *start;

	start = smlm_rp2_copy_row(&row, smlm_kinds_table, named);
	smlm_core_see_copied_code();
#ifndef SMLM_RP2_SEED_ARENA_OVER_DRIVERS
	arena.bytes += (size_t)(start - row.start) * sizeof(*start);
#else
	/* Seeded fault: the arena takes the whole row, whatever was copied. */
	arena.bytes += (size_t)(row.end - row.start) * sizeof(*start);
	(void)start;
#endif
	return (arena);
}
