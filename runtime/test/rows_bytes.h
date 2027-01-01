/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Pages of the log of rows as the tests write them, apart from the specification's tables
 * and from the reader that they check: each offset stands here as a number.
 */

#ifndef ROWS_BYTES_H
#define	ROWS_BYTES_H

#include <stdint.h>

#include "rows.h"

/* Makes page's check that of its other bytes. */
void	rows_bytes_seal(smlm_rows_page_t *page);

/* A head of count names: the project's, the table's and the columns'. */
void	rows_bytes_head(smlm_rows_page_t *page, uint32_t number,
	    const char *const *names, uint32_t count);

/* A page without a row, and then rows behind one another, which must have room. */
void	rows_bytes_begin(smlm_rows_page_t *page, uint32_t columns,
	    uint32_t before, uint64_t time);
void	rows_bytes_add(smlm_rows_page_t *page, uint32_t later,
	    const int32_t *numbers);

#endif /* !ROWS_BYTES_H */
