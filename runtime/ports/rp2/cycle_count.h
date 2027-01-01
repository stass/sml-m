/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The processor's own count of its cycles, for a firmware that measures on a board: on
 * an Arm core SysTick's, which a firmware that counts has for itself, and on a RISC-V
 * core the cycle counter.  A count goes up and wraps past SMLM_RP2_CYCLES_MASK, so the
 * cycles between two are their difference under that mask.
 */

#ifndef SMLM_RP2_CYCLE_COUNT_H
#define	SMLM_RP2_CYCLE_COUNT_H

#include <stdint.h>

#ifndef __riscv
#include "hardware/structs/systick.h"
#include "pico/platform/cpu_regs.h"

#define	SMLM_RP2_CYCLES_MASK	ARM_CPU_PREFIXED(SYST_CVR_BITS)

static inline void
smlm_rp2_cycles_begin(void)
{
	systick_hw->rvr = ARM_CPU_PREFIXED(SYST_RVR_BITS);
	systick_hw->csr = ARM_CPU_PREFIXED(SYST_CSR_CLKSOURCE_BITS) |
	    ARM_CPU_PREFIXED(SYST_CSR_ENABLE_BITS);
}

static inline uint32_t
smlm_rp2_cycles(void)
{
	return (SMLM_RP2_CYCLES_MASK - systick_hw->cvr);
}
#else
#include "core.h"

#define	SMLM_RP2_CYCLES_MASK	UINT32_MAX

/* The port's start lets it count. */
static inline void
smlm_rp2_cycles_begin(void)
{
}

static inline uint32_t
smlm_rp2_cycles(void)
{
	return (smlm_hazard3_read(RVCSR_MCYCLE_OFFSET));
}
#endif

#endif /* !SMLM_RP2_CYCLE_COUNT_H */
