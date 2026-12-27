/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Seed: the engine's thread rounds toward zero. */

void	__wrap_smlm_zephyr_float_modes(void);

void
__wrap_smlm_zephyr_float_modes(void)
{
	__asm__ volatile (
	    "wur.fcr %0\n\t"
	    "wur.fsr %1"
	    : : "r"(1), "r"(0));
}
