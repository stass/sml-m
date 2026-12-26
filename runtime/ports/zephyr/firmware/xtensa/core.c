/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* An Xtensa core's interrupted thread and its cycle counter. */

#include <xtensa_asm2_context.h>
#include <zephyr/kernel.h>

#include "test_core.h"
#include "test_source.h"

#define	CLOCK_LINE	\
	UTIL_CAT(XCHAL_TIMER, UTIL_CAT(CONFIG_XTENSA_TIMER_ID, _INTERRUPT))
BUILD_ASSERT((BIT(CLOCK_LINE) & XCHAL_INTLEVEL1_MASK) != 0,
    "the kernel's clock interrupts through another function");

/* The registers of what the running handler interrupted. */
static const _xtensa_irq_bsa_t *interrupted;

void	*__real_xtensa_excint1_c(void *frame);
void	*__wrap_xtensa_excint1_c(void *frame);

void *
__wrap_xtensa_excint1_c(void *frame)
{
	interrupted = *(const _xtensa_irq_bsa_t *const *)frame;
	return (__real_xtensa_excint1_c(frame));
}

uintptr_t
smlm_zephyr_interrupted_at(void)
{
	return (interrupted->pc);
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
