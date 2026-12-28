/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the lines of a project file take of an arena: an app that names the first few of
 * a list of devices is loaded into an engine over a board, whose program does nothing.
 */

#ifndef SMLM_PLACE_LOAD_H
#define	SMLM_PLACE_LOAD_H

#include <stddef.h>
#include <stdint.h>

#include "container_samples.h"
#include "smlmicro.h"
#include "unit.h"

/* The most lines of an app here. */
enum { PLACE_LINES_MOST = 4 };

/* The lines, each with its kind, by the number that the table of kinds gives it. */
typedef struct {
	const smlm_sample_need_t	*needs;
	const uint32_t			*kinds;
} smlm_place_lines_t;

typedef struct {
	smlm_engine_t	*e;
	uint8_t		*normal;	/* the arena, which its owner frees */
	size_t		 bytes;		/* of it, that the engine asked for */
	size_t		 taken;		/* of it, once an app is loaded */
} smlm_place_host_t;

/* An engine over a board, and an app of the first count of the lines in it. */
void	smlm_place_open(smlm_unit_t *unit, smlm_place_host_t *h,
	    const smlm_board_t *board);
void	smlm_place_load(smlm_unit_t *unit, smlm_place_host_t *h,
	    const smlm_place_lines_t *lines, uint32_t count);

/*
 * Holds an engine's tables and an app of the first line to the same bytes over two
 * boards, the one with an entry that this app does not name.
 */
void	smlm_place_unnamed_is_free(smlm_unit_t *unit, const smlm_board_t *with,
	    const smlm_board_t *without, const smlm_place_lines_t *lines);

/*
 * Holds each line behind the first, up to count of them, to what a device takes with so
 * many parameters and such a state of its driver: its row, the two addresses by which
 * its process finds that and its kind, and the storage of one place.
 */
void	smlm_place_each_takes_one(smlm_unit_t *unit, const smlm_board_t *board,
	    const smlm_place_lines_t *lines, uint32_t count,
	    uint32_t parameters, size_t state);

#endif /* !SMLM_PLACE_LOAD_H */
