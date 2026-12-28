/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm tells of the watch, which has no cable, a button for its loader and a
 * program of its firmware's own; board.h has the words for every board.
 */

#ifndef SMLM_WATCH_WORDS_H
#define SMLM_WATCH_WORDS_H

#include "board.h"

/* What the person does while the watch is looked for. */
void	watch_say_search(FILE *to);

/*
 * Writes how a command on the watch ended, if that is told otherwise than of other
 * boards; false when it is not, and nothing was written.
 */
bool	watch_say_end(FILE *to, const board_outcome_t *outcome);

#endif /* !SMLM_WATCH_WORDS_H */
