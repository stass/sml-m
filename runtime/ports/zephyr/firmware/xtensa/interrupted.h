/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The registers that the kernel saved of the thread that a handler interrupted. */

#ifndef SMLM_ZEPHYR_TEST_INTERRUPTED_H
#define	SMLM_ZEPHYR_TEST_INTERRUPTED_H

#include <xtensa_asm2_context.h>

extern _xtensa_irq_bsa_t	*smlm_zephyr_interrupted;

#endif /* !SMLM_ZEPHYR_TEST_INTERRUPTED_H */
