/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "kept_page.h"

#include "run_line.h"

/* The check stands first in every layout. */
static_assert(SMLM_STORE_HEAD_CHECK_OFFSET == SMLM_ROWS_HEAD_CHECK_OFFSET &&
    SMLM_STORE_HEAD_CHECK_OFFSET == SMLM_ROWS_ROWS_CHECK_OFFSET);

bool
smlm_kept_page_is_erased(const smlm_kept_page_t *page)
{
	for (uint32_t i = 0; i < sizeof(page->bytes); i++)
		if (page->bytes[i] != SMLM_STORE_FILL_BYTE)
			return (false);
	return (true);
}

static uint32_t
check_of(const smlm_kept_page_t *page)
{
	return (smlm_run_crc_end(smlm_run_crc_add(smlm_run_crc_begin(),
	    &page->bytes[SMLM_STORE_CHECKED_FROM],
	    sizeof(page->bytes) - SMLM_STORE_CHECKED_FROM)));
}

bool
smlm_kept_page_is_whole(const smlm_kept_page_t *page)
{
	/* Its check would not hold, and most of a range is erased for most of its life. */
	if (smlm_kept_page_is_erased(page))
		return (false);
	return (check_of(page) == smlm_store_get_le(
	    &page->bytes[SMLM_STORE_HEAD_CHECK_OFFSET], SMLM_STORE_HEAD_CHECK_SIZE));
}

void
smlm_kept_page_seal(smlm_kept_page_t *page)
{
	smlm_store_put_le(&page->bytes[SMLM_STORE_HEAD_CHECK_OFFSET], check_of(page),
	    SMLM_STORE_HEAD_CHECK_SIZE);
}
