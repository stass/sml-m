/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The words of a command that listens to a board, on a stream of this computer that may
 * take nothing for a while: a terminal that is paused, or a pipe whose reader is
 * behind.  The command waits then and reads nothing more from the board, so nothing
 * piles up here, and an interrupt ends the wait.
 */

#ifndef SMLM_OUTPUT_H
#define SMLM_OUTPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The milliseconds that a command waited for its words to be taken, zero at first. */
typedef struct output {
	int64_t	held_ms;
} output_t;

/*
 * The time of a clock that never goes back, in milliseconds, without that in which the
 * words waited: a person's pause is none of the board's.
 */
int64_t	output_now_ms(const output_t *output);

/*
 * Writes the count bytes to the open file fd, however long that takes.  What is left
 * is dropped where nobody will read any more, and once interrupted says so where fd
 * does not take it at once.
 */
void	output_write(output_t *output, int fd, const char *bytes, size_t count,
	    int (*interrupted)(void));

#endif /* !SMLM_OUTPUT_H */
