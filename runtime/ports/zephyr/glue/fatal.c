/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The kernel's hook for a fatal error: an exception, a stack overrun, a failed
 * assertion of Zephyr's.  It never returns, since the kernel would then end
 * the faulting thread alone and run on: the whole firmware has failed, and
 * stays halted until a reset.
 */

#include <zephyr/fatal.h>
#include <zephyr/kernel.h>

#include "zephyr_core.h"

void
k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	static bool entered;

	/*
	 * A fault in the record itself ends it.  After an Arm core's hard fault
	 * it takes no other: it locks up, which resets the chip.
	 */
	if (!entered) {
		smlm_zephyr_fault_t fault = { .reason = reason };

		entered = true;
		smlm_zephyr_fault_read(&fault, esf);
		smlm_zephyr_fault_record(&fault);
	}
	k_fatal_halt(reason);
}
