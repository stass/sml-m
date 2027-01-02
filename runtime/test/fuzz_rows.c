/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "fuzz_rows.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "kept_bytes.h"
#include "rows.h"
#include "rows_bytes.h"

enum {
	UNITS = SMLM_FUZZ_ROWS_UNITS,
	PAGES = 16,		/* of a unit */
	PAGE = 256,
};

static void
require(bool promise)
{
	if (!promise)
		abort();
}

/* ---- the independent reader ---- */

/* What a unit's head says, and the unit in which its start began. */
typedef struct unit {
	bool		 has_head;
	uint32_t	 number;
	uint32_t	 columns;
	const uint8_t	*names;
	size_t		 names_bytes;
	uint32_t	 start;
} unit_t;

static uint64_t
number(const uint8_t *bytes, uint32_t size)
{
	uint64_t value = 0;

	while (size-- > 0)
		value = value << 8 | bytes[size];
	return (value);
}

static bool
is_whole(const smlm_rows_page_t *page)
{
	smlm_rows_page_t sealed = *page;

	kept_bytes_seal(&sealed);
	return (memcmp(&sealed, page, sizeof(sealed)) == 0);
}

static bool
is_erased(const smlm_rows_page_t *page)
{
	smlm_rows_page_t erased;

	memset(&erased, 0xff, sizeof(erased));
	return (memcmp(&erased, page, sizeof(erased)) == 0);
}

static bool
is_letter(uint8_t c)
{
	return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'));
}

static bool
is_name(const uint8_t *name)
{
	const uint32_t length = name[0];

	if (length < 1 || length > 23 || !is_letter(name[1]))
		return (false);
	for (uint32_t i = 2; i <= length; i++)
		if (!is_letter(name[i]) && name[i] != '_' &&
		    !(name[i] >= '0' && name[i] <= '9'))
			return (false);
	return (true);
}

/* A name and its length as they stand in the page. */
static bool
names_equal(const uint8_t *a, const uint8_t *b)
{
	return (a[0] == b[0] && memcmp(a, b, 1 + (size_t)a[0]) == 0);
}

static unit_t
read_unit(const smlm_rows_page_t *page)
{
	const uint8_t *names[10];
	const uint32_t columns = page->bytes[5];
	const uint8_t *at = page->bytes + 8;
	const unit_t none = { .has_head = false };

	if (!is_whole(page) || page->bytes[4] != 1 || columns < 1 || columns > 8)
		return (none);
	for (uint32_t i = 0; i < columns + 2; i++) {
		if (!is_name(at))
			return (none);
		names[i] = at;
		at += 1 + at[0];
	}
	for (uint32_t i = 2; i < columns + 2; i++) {
		if (names_equal(names[i], (const uint8_t *)"\005start") ||
		    names_equal(names[i], (const uint8_t *)"\007seconds"))
			return (none);
		for (uint32_t j = 2; j < i; j++)
			if (names_equal(names[i], names[j]))
				return (none);
	}
	return ((unit_t){
		.has_head = true,
		.number = (uint32_t)number(page->bytes + 6, 2),
		.columns = columns,
		.names = page->bytes + 8,
		.names_bytes = (size_t)(at - (page->bytes + 8)),
	});
}

static void
read_units(const smlm_rows_page_t *range, unit_t units[static UNITS])
{
	for (uint32_t u = 0; u < UNITS; u++) {
		units[u] = read_unit(&range[u * PAGES]);
		units[u].start = u;
		if (u > 0 && units[u].has_head && units[u - 1].has_head &&
		    units[u].number == units[u - 1].number &&
		    units[u].number != u + 1)
			units[u].start = units[u - 1].start;
	}
}

static bool
same_names(const unit_t *a, const unit_t *b)
{
	return (a->has_head && b->has_head && a->columns == b->columns &&
	    a->names_bytes == b->names_bytes &&
	    memcmp(a->names, b->names, a->names_bytes) == 0);
}

/* The rows of a page under the head of unit, or 0. */
static uint32_t
rows_of(const unit_t *unit, const smlm_rows_page_t *page)
{
	const uint64_t count = number(page->bytes + 6, 2);

	if (!unit->has_head || !is_whole(page) || page->bytes[4] != 2 ||
	    page->bytes[5] != unit->columns || count > 16 ||
	    20 + count * 4 * (1 + unit->columns) > PAGE || page->bytes[19] > 0x7f)
		return (0);
	return ((uint32_t)count);
}

/* ---- what is checked ---- */

static void
check_counts(const smlm_rows_page_t *pages, const unit_t units[static UNITS],
    const smlm_rows_range_t *range)
{
	uint32_t used = 0, passed_over = 0;

	for (uint32_t i = 0; i < UNITS * PAGES; i++) {
		const unit_t *unit = &units[i / PAGES];
		const bool is_read = i % PAGES == 0 ? unit->has_head :
		    rows_of(unit, &pages[i]) != 0;

		if (is_whole(&pages[i]))
			used = i / PAGES + 1;
		if (!is_read && !is_erased(&pages[i]))
			passed_over++;
	}
	require(smlm_rows_units_used(range) == used);
	require(smlm_rows_passed_over(range) == passed_over);
}

/* The start whose rows come, as the independent reader follows it. */
typedef struct start {
	uint32_t	count;		/* of the table's up to this one */
	uint32_t	unit;
	uint64_t	added;
} start_t;

static void
check_page(smlm_rows_walk_t *walk, const smlm_rows_page_t *page,
    const unit_t *unit, start_t *start)
{
	const uint32_t count = rows_of(unit, page);
	const uint8_t *at = page->bytes + 20;
	const uint64_t before = number(page->bytes + 8, 4);
	const uint64_t time = number(page->bytes + 12, 8);
	smlm_rows_row_t row;
	uint64_t missing;

	if (count == 0)
		return;
	if (start->count == 0 || start->unit != unit->start)
		*start = (start_t){ .count = start->count + 1, .unit = unit->start };
	missing = before > start->added ? before - start->added : 0;
	start->added = before + count;

	for (uint32_t i = 0; i < count; i++) {
		require(smlm_rows_next_row(walk, &row));
		require(row.ms == time + number(at, 4) && row.ms >= time);
		require(row.start == start->count);
		require(row.missing == (i == 0 ? missing : 0));
		at += 4;
		for (uint32_t c = 0; c < unit->columns; c++, at += 4)
			require((uint32_t)row.numbers[c] == number(at, 4));
	}
}

/* The name that stands at at, behind its length; gives what is behind it. */
static const uint8_t *
check_name(const smlm_rows_name_t *name, const uint8_t *at)
{
	require(name->length == at[0] && name->text == at + 1);
	return (at + 1 + at[0]);
}

static void
check_head(const smlm_rows_head_t *head, const unit_t *unit)
{
	const uint8_t *at = unit->names;

	require(head->number == unit->number);
	require(head->column_count == unit->columns);
	at = check_name(&head->project, at);
	at = check_name(&head->table, at);
	for (uint32_t i = 0; i < unit->columns; i++)
		at = check_name(&head->columns[i], at);
}

static void
check_table(smlm_rows_walk_t *walk, const smlm_rows_page_t *pages,
    const unit_t units[static UNITS], uint32_t first)
{
	start_t start = { 0 };
	smlm_rows_row_t row;

	check_head(&walk->table, &units[first]);
	for (uint32_t i = first * PAGES; i < UNITS * PAGES; i++)
		if (i % PAGES != 0 && same_names(&units[i / PAGES], &units[first]))
			check_page(walk, &pages[i], &units[i / PAGES], &start);
	require(!smlm_rows_next_row(walk, &row));
	require(!smlm_rows_next_row(walk, &row));
}

static void
check_range(const smlm_rows_page_t *pages)
{
	const smlm_rows_range_t range = { .pages = pages, .units = UNITS };
	smlm_rows_walk_t walk = smlm_rows_walk(&range);
	smlm_rows_row_t row;
	unit_t units[UNITS];

	read_units(pages, units);
	check_counts(pages, units, &range);
	require(!smlm_rows_next_row(&walk, &row));
	for (uint32_t u = 0; u < UNITS; u++) {
		bool is_first = units[u].has_head;

		for (uint32_t before = 0; before < u; before++)
			is_first = is_first && !same_names(&units[before], &units[u]);
		if (!is_first)
			continue;
		require(smlm_rows_next_table(&walk));
		check_table(&walk, pages, units, u);
	}
	require(!smlm_rows_next_table(&walk));
	require(!smlm_rows_next_table(&walk));
}

void
smlm_fuzz_rows(const uint8_t *data, size_t size)
{
	const size_t range_bytes = (size_t)UNITS * PAGES * PAGE;
	smlm_rows_page_t *pages = malloc(range_bytes);

	require(pages != NULL);
	memset(pages, 0xff, range_bytes);
	for (size_t at = 1; at < size; at += 1 + PAGE) {
		const size_t left = size - at - 1;
		const uint32_t place = data[at] % (UNITS * PAGES);
		smlm_rows_page_t *page = &pages[place];

		memcpy(page, data + at + 1, left < PAGE ? left : PAGE);
		if (data[0] == SMLM_FUZZ_ROWS_AS_IT_IS)
			continue;
		if (data[0] != SMLM_FUZZ_ROWS_CHECKED)
			page->bytes[4] = place % PAGES == 0 ? 1 : 2;
		kept_bytes_seal(page);
	}
	check_range(pages);
	free(pages);
}

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_fuzz_rows(data, size);
	return (0);
}
