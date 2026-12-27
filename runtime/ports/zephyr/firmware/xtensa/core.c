/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * An Xtensa core's interrupted thread, its cycle counter, and what the engine thread
 * never wrote of its stack.
 */

#include <zephyr/kernel.h>

#include "interrupted.h"
#include "test_core.h"
#include "test_source.h"

#define	CLOCK_LINE	\
	UTIL_CAT(XCHAL_TIMER, UTIL_CAT(CONFIG_XTENSA_TIMER_ID, _INTERRUPT))
BUILD_ASSERT((BIT(CLOCK_LINE) & XCHAL_INTLEVEL1_MASK) != 0,
    "the kernel's clock interrupts through another function");

_xtensa_irq_bsa_t *smlm_zephyr_interrupted;

void	*__real_xtensa_excint1_c(void *frame);
void	*__wrap_xtensa_excint1_c(void *frame);

void *
__wrap_xtensa_excint1_c(void *frame)
{
	smlm_zephyr_interrupted = *(_xtensa_irq_bsa_t *const *)frame;
	return (__real_xtensa_excint1_c(frame));
}

uintptr_t
smlm_zephyr_interrupted_at(void)
{
	return (smlm_zephyr_interrupted->pc);
}

/* The count always runs. */
void
smlm_zephyr_cycles_start(void)
{
}

uint32_t
smlm_zephyr_cycles(void)
{
	uint32_t count;

	__asm__ volatile ("rsr.ccount %0" : "=r"(count));
	return (count);
}

size_t
smlm_zephyr_stack_unused(void)
{
	size_t unused = 0;

	(void)k_thread_stack_space_get(k_current_get(), &unused);
	return (unused);
}
