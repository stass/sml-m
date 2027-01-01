/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The cycles of the processor that a board test counts, on each core of the port: an
 * Arm core's system timer, which counts down and wraps after 24 bits, a tenth of a
 * second, and a RISC-V core's own counter, of which the lower 32 bits are read.
 */

#ifndef SMLM_RP2_CYCLE_COUNT_H
#define	SMLM_RP2_CYCLE_COUNT_H

#include <stdint.h>

#ifndef __riscv
#include "hardware/structs/systick.h"
#include "pico/platform/cpu_regs.h"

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
	return (ARM_CPU_PREFIXED(SYST_CVR_BITS) - systick_hw->cvr);
}

/* Those from one count to another within one wrap. */
static inline uint32_t
smlm_rp2_cycles_between(uint32_t from, uint32_t to)
{
	return ((to - from) & ARM_CPU_PREFIXED(SYST_CVR_BITS));
}
#else
#include "core.h"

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

static inline uint32_t
smlm_rp2_cycles_between(uint32_t from, uint32_t to)
{
	return (to - from);
}
#endif

#endif /* !SMLM_RP2_CYCLE_COUNT_H */
