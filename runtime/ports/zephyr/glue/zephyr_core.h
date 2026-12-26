/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What of the glue is written once for each architecture, in the directory by
 * Zephyr's name for it.
 */

#ifndef SMLM_ZEPHYR_CORE_H
#define	SMLM_ZEPHYR_CORE_H

#include <zephyr/kernel.h>

#include "smlm_zephyr.h"

/*
 * Sets the modes that the engine computes in for the calling thread: to nearest,
 * subnormals kept, NaNs propagated, no exception of the FPU's taken.
 */
void	smlm_zephyr_float_modes(void);

/*
 * Puts into fault what the kernel's frame of a fatal error says, or that it
 * says nothing: esf is NULL when the kernel has none.
 */
void	smlm_zephyr_fault_read(smlm_zephyr_fault_t *fault,
	    const struct arch_esf *esf);

/* The record's next word, by a name that lives as long as the firmware. */
static inline void
smlm_zephyr_fault_add(smlm_zephyr_fault_t *fault, smlm_zephyr_fault_word_t word)
{
	/* A record cut short is worth more than none. */
	if (fault->count < ARRAY_SIZE(fault->words))
		fault->words[fault->count++] = word;
}

static inline void
smlm_zephyr_fault_word(smlm_zephyr_fault_t *fault, const char *name,
    uint32_t value)
{
	smlm_zephyr_fault_add(fault, (smlm_zephyr_fault_word_t){
	    .name = name, .value = value });
}

static inline void
smlm_zephyr_fault_missing(smlm_zephyr_fault_t *fault, const char *name)
{
	smlm_zephyr_fault_add(fault, (smlm_zephyr_fault_word_t){
	    .name = name, .missing = true });
}

#endif /* !SMLM_ZEPHYR_CORE_H */
