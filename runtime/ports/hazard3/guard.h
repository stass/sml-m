/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The guard below the stack of a Hazard3: a region of its protection unit with no
 * permission, so that a stack's overrun faults at its first store instead of
 * writing below the stack.  All of a firmware runs in machine mode, to which a
 * region applies where it is locked, or where a register of this core's own says so
 * (the RP2350's datasheet, 3.8.3.2).  The guard is locked, so that nothing opens
 * it before the core's reset; a second call therefore changes nothing.
 */

#ifndef SMLM_HAZARD3_GUARD_H
#define	SMLM_HAZARD3_GUARD_H

#include <stddef.h>
#include <stdint.h>

/*
 * Closes the bytes from start on, a power of two of at least 32 to which start is
 * aligned: the core's regions have no other shape (3.8.3.1), and another start or
 * size closes other bytes, so the linker script that places the range asserts
 * both.  The region is the
 * first, the one that no other overrides, and the three whose settings share its
 * register are off.
 *
 * The seed SMLM_HAZARD3_SEED_UNLOCKED_GUARD leaves the region unlocked, and so to
 * the modes that a firmware never runs in.
 */
static inline void
smlm_hazard3_close(const void *start, size_t bytes)
{
	enum { NAPOT = 3u << 3, LOCK = 1u << 7 };
	uint32_t region = (uint32_t)(uintptr_t)start >> 2 |
	    ((uint32_t)bytes / 8 - 1);
	uint32_t closed = NAPOT | LOCK;

#ifdef SMLM_HAZARD3_SEED_UNLOCKED_GUARD
	closed = NAPOT;
#endif
	__asm__ volatile ("csrw pmpaddr0, %0" : : "r"(region));
	__asm__ volatile ("csrw pmpcfg0, %0" : : "r"(closed));
}

#endif /* !SMLM_HAZARD3_GUARD_H */
