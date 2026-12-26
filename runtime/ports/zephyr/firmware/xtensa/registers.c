/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes every register of an Xtensa core's FPU and its modes.  The compiler is
 * told which, and the calling convention keeps none of them for a caller: what
 * keeps an interrupted thread's is the kernel alone.
 */

#include <stdint.h>

#include "test_source.h"

/* Rounding toward zero. */
#define	OTHER_MODES	1u
/* Every flag of an exception. */
#define	OTHER_STATUS	(0x1fu << 7)

void
smlm_zephyr_write_registers(void)
{
	static const uint32_t other = 0x7fa5a5a5u;

	__asm__ volatile (
	    "wfr f0, %0\n\t"
	    "wfr f1, %0\n\t"
	    "wfr f2, %0\n\t"
	    "wfr f3, %0\n\t"
	    "wfr f4, %0\n\t"
	    "wfr f5, %0\n\t"
	    "wfr f6, %0\n\t"
	    "wfr f7, %0\n\t"
	    "wfr f8, %0\n\t"
	    "wfr f9, %0\n\t"
	    "wfr f10, %0\n\t"
	    "wfr f11, %0\n\t"
	    "wfr f12, %0\n\t"
	    "wfr f13, %0\n\t"
	    "wfr f14, %0\n\t"
	    "wfr f15, %0\n\t"
	    "wur.fcr %1\n\t"
	    "wur.fsr %2"
	    : : "r"(other), "r"(OTHER_MODES), "r"(OTHER_STATUS)
	    : "f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9",
	      "f10", "f11", "f12", "f13", "f14", "f15");
}
