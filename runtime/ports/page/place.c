/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The rule that places the parts: place.h.
 *
 * Seeded fault: SMLM_PAGE_SEED_NO_LIBRARY looks at no library.
 */

#include "place.h"

enum { CODES = 32 };	/* a library's code is below */

static bool
same(const char *a, const char *b)
{
	while (*a != '\0' && *a == *b) {
		a++;
		b++;
	}
	return (*a == *b);
}

static smlm_page_part_t
part_of_kind(smlm_page_kind_t kind)
{
	smlm_page_kind_info_t row = { .part = SMLM_PAGE_PART_NONE };

	(void)smlm_page_kind_lookup(kind, &row);
	return (row.part);
}

/* Whether the board's entry tells the part, which is then at *part. */
static bool
part_at_entry(const smlm_page_held_t *held, smlm_page_part_t *part)
{
	smlm_page_at_entry_info_t row;

	for (uint32_t i = 1; smlm_page_at_entry_lookup(i, &row); i++)
		if (row.kind == held->kind && same(row.entry, held->entry)) {
			*part = row.part;
			return (true);
		}
	return (false);
}

/* The part by the libraries of the device's kind, or the kind's own. */
static smlm_page_part_t
part_by_library(smlm_page_kind_t kind, uint32_t of_kind, uint32_t libraries)
{
	const smlm_page_part_t own = part_of_kind(kind);
	smlm_page_part_t part = own;
	smlm_page_library_info_t row;
	bool doubtful = false;
	uint32_t named = 0;

#ifdef SMLM_PAGE_SEED_NO_LIBRARY
	libraries = 0;
#endif
	for (uint8_t code = 0; code < CODES; code++) {
		if ((libraries >> code & 1) == 0 ||
		    !smlm_page_library_lookup(code, &row) || row.kind != kind)
			continue;
		named++;
		part = row.part;
		doubtful = doubtful || row.part != own;
	}
	if (!doubtful)
		return (own);
	return (named == 1 && of_kind == 1 ? part : SMLM_PAGE_PART_NONE);
}

smlm_page_part_t
smlm_page_part_of(const smlm_page_held_t *held, uint32_t of_kind,
    uint32_t libraries)
{
	smlm_page_at_address_info_t row;
	smlm_page_part_t part;

	if (smlm_page_at_address_lookup(held->address, &row) &&
	    row.kind == held->kind)
		return (row.part);
	if (part_at_entry(held, &part))
		return (part);
	return (part_by_library(held->kind, of_kind, libraries));
}
