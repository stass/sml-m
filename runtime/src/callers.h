/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The callers of the code whose fault ended a process, for whoever asks after
 * the end: the places where each would have gone on, the innermost first, with
 * a run of equal ones, which a recursion leaves, once.
 *
 * They are read out of the stack that the process left, from its top down, and
 * the next process of the slot clears that stack from its top down.  So a record
 * of them is a walk that can stop at any word and go on later: what it has
 * passed is in the record, and may be cleared; what it has not is still in the
 * stack.  Reading a part of the stack before that part is cleared loses
 * nothing, and takes no more steps than the part has words.
 *
 * SMLM_CALLERS_SEED_COUNTED_ANEW plants a fault that the tests must catch.
 */

#ifndef SMLM_CALLERS_H
#define SMLM_CALLERS_H

#include <stdint.h>

#include "smlmicro.h"

/*
 * places holds those found, and 0 behind the last: no caller goes on at the
 * start of the code, where no call can end.  base is the word of the stack at
 * which the frame starts whose caller is the next to be read, and 0 when none
 * is left, or none is wanted.
 */
typedef struct smlm_callers smlm_callers_t;

struct smlm_callers {
	uint32_t	base;
	uint32_t	places[SMLM_HEALTH_CALLERS];
};

/*
 * Reads on in callers through the frame records that lie in stack at the word
 * from and above it.  With from 0 the walk ends: base is 0.
 */
void	smlm_callers_read(smlm_callers_t *callers, const uint32_t *stack,
    uint32_t from);

/* How many callers have been found. */
uint32_t	smlm_callers_count(const smlm_callers_t *callers);

#endif /* SMLM_CALLERS_H */
