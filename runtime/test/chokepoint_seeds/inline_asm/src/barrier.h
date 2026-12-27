/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A seeded fault: a source that every port shares names an instruction. */

static inline void
barrier(void)
{
	__asm__ __volatile__ ("dmb");
}
