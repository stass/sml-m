/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the start of a firmware sets in a Cortex-M33 with an FPU: the main stack's
 * limit and the modes of floating point.  Always inline, since a start runs before
 * its functions are copied to where they run.
 */

#ifndef SMLM_ARM_M_MAINLINE_H
#define SMLM_ARM_M_MAINLINE_H

#include <stdint.h>

/*
 * The main stack's limit, MSPLIM: a push below it raises a stack-overflow fault
 * before it writes.  Set before a start pushes anything.
 */
[[gnu::always_inline]] static inline void
smlm_arm_m_limit_main_stack(const void *lowest)
{
	__asm__ volatile ("msr msplim, %0" : : "r"(lowest));
}

/*
 * The mode fields of FPSCR and FPDSCR, at the same bits in both:
 * alternative half precision (AHP), default NaN (DN), flush-to-zero (FZ)
 * and the rounding mode (RMode).  Zero in each is IEEE 754's behavior.
 */
#define SMLM_ARM_M_FPSCR_MODES	(1u << 26 | 1u << 25 | 1u << 24 | 3u << 22)

/* The register whose modes a new floating-point context takes. */
#define SMLM_ARM_M_FPDSCR	((volatile uint32_t *)0xe000ef3cu)

/*
 * The modes the runtime relies on: rounding to nearest, subnormals kept,
 * NaNs propagated, IEEE half precision.  FPSCR gets them for the reset
 * code and the engine thread, FPDSCR for every handler, whose new context
 * takes its modes from it.  The FPU is enabled before.
 */
[[gnu::always_inline]] static inline void
smlm_arm_m_set_float_modes(void)
{
	*SMLM_ARM_M_FPDSCR &= ~SMLM_ARM_M_FPSCR_MODES;
	__builtin_arm_set_fpscr(__builtin_arm_get_fpscr() &
	    ~SMLM_ARM_M_FPSCR_MODES);
	__builtin_arm_isb(0xf);
}

#endif
