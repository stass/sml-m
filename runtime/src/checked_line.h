/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The check that a line of the console has as its first field, eight hex digits
 * behind the tag and a space: the CRC-32 of the line's other bytes, which are
 * those before the newline without the check and the space before it.
 */

#ifndef SMLM_CHECKED_LINE_H
#define SMLM_CHECKED_LINE_H

#include <stddef.h>
#include <stdint.h>

#include "run_line.h"

#define	SMLM_CHECK_DIGITS	8

/* Of the count bytes at line, whose tag ends at tag and whose check is behind it. */
static inline uint32_t
smlm_line_check(const uint8_t *line, size_t count, size_t tag)
{
	const size_t rest = tag + 1 + SMLM_CHECK_DIGITS;
	const smlm_run_crc_t crc = smlm_run_crc_add(smlm_run_crc_begin(), line,
	    tag);

	return (smlm_run_crc_end(smlm_run_crc_add(crc, line + rest,
	    count - rest)));
}

#endif /* !SMLM_CHECKED_LINE_H */
