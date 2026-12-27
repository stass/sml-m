/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A case of the rehearsal: steps, each named by a letter that the computer sends.  A
 * step begins at a start of its own, and the next start finds how it ended.
 */

#ifndef SMLM_BANGLEJS2_REHEARSAL_CASES_H
#define	SMLM_BANGLEJS2_REHEARSAL_CASES_H

#include <stddef.h>
#include <stdint.h>

#include "rehearsal.h"

/* The case's name on the console. */
extern const char	smlm_case_name[];

/* What the first stage leaves of the slow clock before a step. */
smlm_clock_left_t	smlm_case_clock(uint32_t step);

/* Called in the loop: once, right after a feed, and on each later pass. */
void	smlm_case_begin(uint32_t step);
void	smlm_case_turn(uint32_t step);

/* What the case adds to the line, behind a blank. */
void	smlm_case_say(char *text, size_t bytes);

/* The step of this start, by its letter, or 0. */
uint32_t	smlm_rehearsal_step(void);

/*
 * Goes no further, and notes how long, until the watchdog resets the chip.  One that
 * does not come within three of its periods does not come: the chip is then reset
 * by software, which the next start tells from the watchdog.
 */
_Noreturn void	smlm_rehearsal_hang(void);

/* Ends a step, whose end the next start says. */
_Noreturn void	smlm_rehearsal_end(void);

/* The longest that a step waits for the watchdog. */
enum { SMLM_REHEARSAL_MOST_MS = 15000 };

#endif /* !SMLM_BANGLEJS2_REHEARSAL_CASES_H */
