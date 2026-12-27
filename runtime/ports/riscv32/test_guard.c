/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The region that reset closed, as the core gives its address back, is that of the
 * closed range, whatever the core gives for the bits that it does not decode; and
 * regions that differ in the first bit that it does decode are told apart.  In a
 * seed's build reset closes another region, which ends the run as failed.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guard.h"
#include "virt.h"

extern const uint8_t smlm_virt_guard_start[];
extern const uint8_t smlm_virt_guard_end[];

static bool
is_region(uint32_t held, const void *start, size_t bytes)
{
	return (smlm_hazard3_region_is(held & ~SMLM_HAZARD3_UNDECODED, start,
	    bytes) &&
	    smlm_hazard3_region_is(held | SMLM_HAZARD3_UNDECODED, start,
	    bytes));
}

int
smlm_virt_main(void)
{
	const size_t bytes = (size_t)(smlm_virt_guard_end -
	    smlm_virt_guard_start);
	const uint32_t smallest = smlm_hazard3_region(smlm_virt_guard_start,
	    32);
	uint32_t held;

	__asm__ volatile ("csrr %0, pmpaddr0" : "=r"(held));
	if (!is_region(held, smlm_virt_guard_start, bytes)) {
		smlm_virt_puts("guard: another region\n");
		return (SMLM_VIRT_EXIT_FAIL);
	}
	if (!is_region(smallest, smlm_virt_guard_start, 32) ||
	    is_region(smallest, smlm_virt_guard_start, 64) ||
	    is_region(smallest, smlm_virt_guard_start + 32, 32)) {
		smlm_virt_puts("guard: the smallest regions look alike\n");
		return (SMLM_VIRT_EXIT_FAIL);
	}
	return (SMLM_VIRT_EXIT_PASS);
}
