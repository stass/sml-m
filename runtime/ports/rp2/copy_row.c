/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "drivers.h"

uint32_t *
smlm_rp2_copy_row(const smlm_rp2_row_t *row, const smlm_kind_t kinds[],
    uint32_t named)
{
	uint32_t *start = row->end;
	const uint32_t *from;

	for (size_t i = 0; i < row->count; i++)
		if ((named >> (row->parts[i].kind - kinds) & 1u) != 0 &&
		    row->parts[i].start < start)
#ifndef SMLM_RP2_SEED_PART_TOO_NEAR
			start = row->parts[i].start;
#else
			/* Seeded fault: a kind has the part before its own. */
			start = i > 0 ? row->parts[i - 1].start : row->end;
#endif
#ifndef SMLM_RP2_SEED_ROW_FROM_ITS_START
	from = row->load + (start - row->start);
#else
	/* Seeded fault: whatever is copied, the row's first bytes are. */
	from = row->load;
#endif
	for (uint32_t *to = start; to < row->end; )
		*to++ = *from++;
	return (start);
}
