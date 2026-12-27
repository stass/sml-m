/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Seed: no look at how deep the engine thread's stack went. */

void	__wrap_smlm_zephyr_stack_check(void);

void
__wrap_smlm_zephyr_stack_check(void)
{
}
