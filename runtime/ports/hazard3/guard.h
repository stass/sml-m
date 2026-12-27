/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The guard below the stack of a Hazard3: a region of its protection unit with no
 * permission, so that a stack's overrun faults at its first store instead of
 * writing below the stack.  All of a firmware runs in machine mode, to which a
 * region applies where it is locked, or where a register of this core's own says so.
 * The guard is locked, so that nothing opens it before the core's reset; a second
 * call therefore changes nothing.
 */

#ifndef SMLM_HAZARD3_GUARD_H
#define	SMLM_HAZARD3_GUARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * What the unit is told of the bytes from start on, a power of two of at least 32 to
 * which start is aligned: the core's regions have no other shape, and another
 * start or size closes other bytes, so what places the range holds both.
 */
static inline uint32_t
smlm_hazard3_region(const void *start, size_t bytes)
{
	return ((uint32_t)(uintptr_t)start >> 2 | ((uint32_t)bytes / 8 - 1));
}

/*
 * The bits of a region's address that this core does not decode, since its smallest
 * region is of 32 bytes.  What it gives back for them says nothing of the region: an
 * RP2350's reads them as zeros while the region is on, against its datasheet, and as
 * ones while it is off.
 */
#define	SMLM_HAZARD3_UNDECODED	3u

/* Whether held, a region's address as the core gives it back, is that of these bytes. */
static inline bool
smlm_hazard3_region_is(uint32_t held, const void *start, size_t bytes)
{
	return (((held ^ smlm_hazard3_region(start, bytes)) &
	    ~SMLM_HAZARD3_UNDECODED) == 0);
}

/*
 * A closed region's settings.  The seed SMLM_HAZARD3_SEED_UNLOCKED_GUARD leaves it
 * unlocked, and so to the modes that a firmware never runs in.
 */
#ifdef SMLM_HAZARD3_SEED_UNLOCKED_GUARD
#define	SMLM_HAZARD3_CLOSED	(3u << 3)
#else
#define	SMLM_HAZARD3_CLOSED	(3u << 3 | 1u << 7)
#endif

/*
 * Closes the bytes from start on by the first region, the one that no other overrides;
 * the three whose settings share its register are off.  The seeds close as many bytes
 * below them, or the first half alone.
 */
static inline void
smlm_hazard3_close(const void *start, size_t bytes)
{
#if defined(SMLM_HAZARD3_SEED_GUARD_ELSEWHERE)
	start = (const void *)((uintptr_t)start - bytes);
#elif defined(SMLM_HAZARD3_SEED_GUARD_HALF)
	bytes /= 2;
#endif
	__asm__ volatile ("csrw pmpaddr0, %0" : :
	    "r"(smlm_hazard3_region(start, bytes)));
	__asm__ volatile ("csrw pmpcfg0, %0" : : "r"(SMLM_HAZARD3_CLOSED));
}

/* The same by the second, which a test puts under a stack of its own. */
static inline void
smlm_hazard3_close_second(const void *start, size_t bytes)
{
	__asm__ volatile ("csrw pmpaddr1, %0" : :
	    "r"(smlm_hazard3_region(start, bytes)));
	__asm__ volatile ("csrs pmpcfg0, %0" : :
	    "r"(SMLM_HAZARD3_CLOSED << 8));
}

#endif /* !SMLM_HAZARD3_GUARD_H */
