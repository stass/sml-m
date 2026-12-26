/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* An Arm Cortex-M core's interrupted thread and its cycle counter. */

#include <zephyr/kernel.h>

#include <cmsis_core.h>

#include "test_core.h"
#include "test_source.h"

/* A core without a Secure state has no bit that stops its count there. */
#ifndef DWT_CTRL_CYCDISS_Msk
#define	DWT_CTRL_CYCDISS_Msk	0u
#endif

uintptr_t
smlm_zephyr_interrupted_at(void)
{
	const struct arch_esf *frame = (const struct arch_esf *)__get_PSP();

	return (frame->basic.pc);
}

void
smlm_zephyr_cycles_start(void)
{
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL = (DWT->CTRL & ~DWT_CTRL_CYCDISS_Msk) |
	    DWT_CTRL_CYCCNTENA_Msk;
	__DSB();
	__ISB();
}

uint32_t
smlm_zephyr_cycles(void)
{
	return (DWT->CYCCNT);
}
