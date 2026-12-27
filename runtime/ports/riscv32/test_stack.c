/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A stack that overruns ends the run where it first stores below its end, in
 * the region that reset closed, and the exception is reported though no byte of
 * the stack is left.  Without the region the recursion goes on, and the
 * firmware ends as a test that failed.
 */

#include <stdint.h>

#include "virt.h"

/* More than the stack holds, less than the closed range below it. */
enum { FRAME = 1024, DEPTH = 128 };

[[gnu::noinline]] static uint32_t
overrun(uint32_t depth)
{
	uint32_t frame[FRAME / sizeof(uint32_t)];

	frame[0] = depth;
	/* Whatever reads the frame here keeps all of it. */
	__asm__ volatile ("" : : "r"(frame) : "memory");
	return (depth == 0 ? 0 : overrun(depth - 1) + frame[0]);
}

int
smlm_virt_main(void)
{
	(void)overrun(DEPTH);
	smlm_virt_puts("stack: written below its end\n");
	return (SMLM_VIRT_EXIT_FAIL);
}
