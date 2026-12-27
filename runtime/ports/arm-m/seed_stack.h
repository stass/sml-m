/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * The seeds of the stack bound (seed_stack.c, seed_steps.c), which any port's
 * firmware can link: small programs that the bound refuses, each for one rule.
 * None runs.
 */

#ifndef SMLM_SEED_STACK_H
#define SMLM_SEED_STACK_H

#include <stdint.h>

/* What the port's main calls, and whose answer it uses. */
uint32_t	smlm_seed_value(void);

/* A function whose frame size no record gives. */
uint32_t	smlm_seed_unrecorded(uint32_t);

#endif /* SMLM_SEED_STACK_H */
