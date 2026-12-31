/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* smlm's exit status after the work on a board (board.h). */

#include "board.h"
#include "host_loop.h"

int
board_exit_status(const board_outcome_t *o)
{
	if (o->end == BOARD_RUNS || o->end == BOARD_CLEARED ||
	    o->end == BOARD_INSTALLED || o->end == BOARD_LEFT ||
	    (o->end == BOARD_PROGRAM_ENDED && !board_has_fault(&o->report)))
		return (HOST_EXIT_SUCCESS);
	return (o->changed ? HOST_EXIT_FAILED : HOST_EXIT_REFUSED);
}
