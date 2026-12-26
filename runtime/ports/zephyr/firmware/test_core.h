/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What of the test firmware is written once for each architecture, in the
 * directory by Zephyr's name for it, beside the part of test_source.h that is.
 */

#ifndef SMLM_ZEPHYR_TEST_CORE_H
#define	SMLM_ZEPHYR_TEST_CORE_H

#include <stdint.h>

/*
 * In the handler of a kernel timer that interrupted a thread: the address of
 * the instruction at which the thread goes on.
 */
uintptr_t	smlm_zephyr_interrupted_at(void);

#endif /* !SMLM_ZEPHYR_TEST_CORE_H */
