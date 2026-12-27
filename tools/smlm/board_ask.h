/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The question at a terminal which of several boards is meant (board.h,
 * choose()).
 */

#ifndef SMLM_BOARD_ASK_H
#define SMLM_BOARD_ASK_H

#include <stdio.h>

#include "board.h"

/*
 * Writes the outcome's boards, each with its number, and reads a number from the
 * descriptor from until one of the list comes.  That board's place in the outcome;
 * BOARD_NONE_CHOSEN at an empty line, the end of the input or once interrupted
 * says so; BOARD_LEFT_MEANWHILE once watch says no of watched; or
 * BOARD_NOBODY_ASKED, with nothing written, unless both are terminals.
 * What was typed before the question is dropped.
 */
int	board_ask(int from, FILE *to, const board_outcome_t *outcome,
    int (*interrupted)(void), board_watch_t *watch, void *watched);

#endif /* !SMLM_BOARD_ASK_H */
