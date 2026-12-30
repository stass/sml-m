/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the verdict on an image takes of a C library's header of this name, which the
 * module has not: its memory, which the port lends it from what the board has.
 */

#ifndef SMLM_PAGE_STDLIB_H
#define	SMLM_PAGE_STDLIB_H

#include <stddef.h>

/* Null bytes, count times bytes of them, until the next verdict; or null. */
void	*smlm_page_lend(size_t count, size_t bytes);

#define	malloc(bytes)		smlm_page_lend(1, (bytes))
#define	calloc(count, bytes)	smlm_page_lend((count), (bytes))
#define	free(lent)		((void)(lent))

#endif /* !SMLM_PAGE_STDLIB_H */
