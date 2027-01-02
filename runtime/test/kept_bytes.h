/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The check of a page that a board keeps without power (src/kept_page.h) as the tests make
 * it, apart from the specification's tables and from the code that they check: 4 bytes over
 * the 252 that follow them.
 */

#ifndef KEPT_BYTES_H
#define	KEPT_BYTES_H

#include <stdbool.h>

#include "kept_page.h"

/* Makes page's check that of its other bytes. */
void	kept_bytes_seal(smlm_kept_page_t *page);

bool	kept_bytes_is_whole(const smlm_kept_page_t *page);

#endif /* !KEPT_BYTES_H */
