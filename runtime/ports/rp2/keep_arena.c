/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The room of what a program keeps without power: keep.h. */

#include "drivers.h"
#include "keep.h"
#include "pins.h"
#include "smlm_kinds.h"
#include "unit_turn.h"

static_assert(alignof(smlm_store_devices_t) <= SMLM_ARENA_ALIGN);

/*
 * Whether one of the kinds in named is a kept value's: its entry finds the store here.  A
 * firmware for two boards has all entries of both in the table of smlm_board.
 */
static bool
names_a_kept_value(uint32_t named)
{
	for (uint32_t i = 0; i < smlm_board.device_count; i++) {
		const smlm_device_t *entry = &smlm_board.devices[i];
		const uint32_t kind = (uint32_t)(entry->kind - smlm_kinds_table);

		if (entry->state == &smlm_rp2_kept && (named >> kind & 1) != 0)
			return (true);
	}
	return (false);
}

smlm_arena_t
smlm_rp2_keep_take(uint32_t named)
{
	smlm_arena_t arena = smlm_rp2_take_drivers(named);

	if (!names_a_kept_value(named))
		return (arena);
	smlm_rp2_kept = arena.base;
#ifndef SMLM_RP2_SEED_KEEP_IN_ARENA
	/* Seeded fault: without this, the engine has the same bytes. */
	arena.base = smlm_rp2_kept + 1;
	arena.bytes -= sizeof(*smlm_rp2_kept);
#endif
	smlm_store_devices_open(smlm_rp2_kept, SMLM_RP2_TICK_HZ,
	    SMLM_STORE_RP2040_PACE_MS);
	return (arena);
}
