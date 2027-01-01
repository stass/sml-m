/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the reader of rows.  An input is a mode and then pages of a small
 * range, each its place in the range and its bytes; what is missing is erased.  The pages
 * are as they stand, or each has its check made right, or its check and the layout of its
 * place, so that the input's bytes lie behind them.
 *
 * It checks that the range is read as an independent reader reads it: the units in use, the
 * pages passed over, and every row of every table with its time, its start and the rows
 * missing before it.  A broken promise aborts, which a fuzzing engine reports as a crash.
 */

#ifndef SMLM_FUZZ_ROWS_H
#define	SMLM_FUZZ_ROWS_H

#include <stddef.h>
#include <stdint.h>

/* The first byte of an input; any other is taken as the last. */
enum {
	SMLM_FUZZ_ROWS_AS_IT_IS,
	SMLM_FUZZ_ROWS_CHECKED,
	SMLM_FUZZ_ROWS_SEALED,
};

/* The range's units. */
enum { SMLM_FUZZ_ROWS_UNITS = 4 };

void	smlm_fuzz_rows(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_ROWS_H */
