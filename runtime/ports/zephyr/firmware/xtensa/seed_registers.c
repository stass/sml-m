/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Seed: a handler that changes a register of the FPU of the thread that it
 * interrupted.  The kernel has saved every one and gives them back, so what a
 * handler leaves changed is what it wrote there.
 */

#include <zephyr/kernel.h>

#include "interrupted.h"

void	__real_smlm_zephyr_write_registers(void);
void	__wrap_smlm_zephyr_write_registers(void);

void
__wrap_smlm_zephyr_write_registers(void)
{
	__real_smlm_zephyr_write_registers();
	if (k_is_in_isr())
		smlm_zephyr_interrupted->fpu10 = 0x3f800000;
}
