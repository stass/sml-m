/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The drivers' row: the code of the drivers that runs from SRAM, at the arena's end,
 * in a firmware that knows its one program before it makes the engine.  Each part has
 * the code of some kinds of device, and what it needs of the drivers' lies in it or
 * behind it, so a program needs the row from the first part of a kind that it names on.
 * What lies in which part the build derives (driver_code.rb).
 *
 * The arena of smlm_rp2_arena() has none of the row.  Until something is taken the row
 * holds no code: no driver may be configured, and no line of one turned on.
 */

#ifndef SMLM_RP2_DRIVERS_H
#define	SMLM_RP2_DRIVERS_H

#include <stddef.h>
#include <stdint.h>

#include "smlmicro.h"

/* That a kind's code is there from start on, as the link writes it (driver_code.rb). */
typedef struct smlm_rp2_part {
	const smlm_kind_t	*kind;
	uint32_t		*start;
} smlm_rp2_part_t;

/* A row: where it runs, where it lies in flash, and count parts at parts. */
typedef struct smlm_rp2_row {
	uint32_t		*start, *end;
	const uint32_t		*load;
	const smlm_rp2_part_t	*parts;
	size_t			 count;
} smlm_rp2_row_t;

/*
 * Copies what the kinds named need, bit i for the one at place i of kinds, and returns
 * where it starts, the row's end for none.  A kind with no part needs none.
 */
uint32_t	*smlm_rp2_copy_row(const smlm_rp2_row_t *row,
    const smlm_kind_t kinds[], uint32_t named);

/*
 * Copies the firmware's own row for a program that names no kind but those in named, of
 * smlm_kinds_table, and returns the arena for an engine that loads no other: up to where
 * the copy starts.  Called once, and before any engine.
 */
smlm_arena_t	smlm_rp2_take_drivers(uint32_t named);

#endif /* !SMLM_RP2_DRIVERS_H */
