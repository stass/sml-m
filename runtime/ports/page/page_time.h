/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The time of the board that a page draws, for the port's parts that need it. */

#ifndef SMLM_PAGE_TIME_H
#define	SMLM_PAGE_TIME_H

#include <stdint.h>

/* Microseconds on the caller's clock, which never decrease within a program. */
uint64_t	smlm_page_now(void);

#endif /* !SMLM_PAGE_TIME_H */
