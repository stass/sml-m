/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The page that a board keeps without power: 256 bytes that are written once behind an
 * erase, and that say by a check of their own whether they are whole.  A slot of the store
 * (store.h) is one, and so is each page of the log of rows (rows.h); what stands in it is
 * theirs.
 *
 * Freestanding, with no static state.
 */

#ifndef SMLM_KEPT_PAGE_H
#define	SMLM_KEPT_PAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "smlm_rows.h"
#include "smlm_store.h"

/* The two tables state one form, which their specifications load from one file. */
static_assert(SMLM_ROWS_PAGE_BYTES == SMLM_STORE_SLOT_BYTES);

typedef struct smlm_kept_page {
	uint8_t	bytes[SMLM_STORE_SLOT_BYTES];
} smlm_kept_page_t;

/* Whether page is as an erase leaves it.  Ends at the first byte that was written. */
bool	smlm_kept_page_is_erased(const smlm_kept_page_t *page);

/* Whether page passes its check, whatever it says.  An erased page does not. */
bool	smlm_kept_page_is_whole(const smlm_kept_page_t *page);

/* Makes page whole, whose other bytes are all in place: its check becomes theirs. */
void	smlm_kept_page_seal(smlm_kept_page_t *page);

#endif /* !SMLM_KEPT_PAGE_H */
