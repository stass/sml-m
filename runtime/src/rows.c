/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "rows.h"

#include <stddef.h>

#include "run_line.h"

/* One check serves both layouts. */
static_assert(SMLM_ROWS_HEAD_CHECK_OFFSET == SMLM_ROWS_ROWS_CHECK_OFFSET);

/* A head has room for the most names, all of the greatest length. */
static_assert(SMLM_ROWS_HEAD_SIZE + (2 + SMLM_ROWS_COLUMNS_MOST) *
    (1 + SMLM_ROWS_NAME_BYTES) <= SMLM_ROWS_PAGE_BYTES);

/* ---- a page ---- */

/* Ends at the first byte that was written, so a written page costs one or a few. */
static bool
is_erased(const smlm_rows_page_t *page)
{
	for (uint32_t i = 0; i < SMLM_ROWS_PAGE_BYTES; i++)
		if (page->bytes[i] != SMLM_ROWS_FILL_BYTE)
			return (false);
	return (true);
}

bool
smlm_rows_is_whole(const smlm_rows_page_t *page)
{
	uint32_t check;

	/* Its check would not hold, and most of a range is erased for most of its life. */
	if (is_erased(page))
		return (false);

	check = smlm_run_crc_end(smlm_run_crc_add(smlm_run_crc_begin(),
	    &page->bytes[SMLM_ROWS_CHECKED_FROM],
	    SMLM_ROWS_PAGE_BYTES - SMLM_ROWS_CHECKED_FROM));
	return (check == smlm_rows_get_le(
	    &page->bytes[SMLM_ROWS_HEAD_CHECK_OFFSET], SMLM_ROWS_HEAD_CHECK_SIZE));
}

/* ---- a head ---- */

/* Whether character may be the first of a name, or may stand behind the first. */
static bool
may_stand(uint8_t character, bool is_first)
{
#define	SORT(enumerator, name)	enumerator,
	static const smlm_rows_name_character_t sorts[] = {
		SMLM_ROWS_NAME_CHARACTER_LIST(SORT)
	};
#undef SORT
	smlm_rows_name_character_info_t sort;

	for (uint32_t i = 0; i < SMLM_ROWS_NAME_CHARACTER_COUNT; i++) {
		if (!smlm_rows_name_character_lookup(sorts[i], &sort) ||
		    (is_first && !sort.begins))
			continue;
		for (const char *of_sort = sort.characters; *of_sort != '\0'; of_sort++)
			if ((uint8_t)*of_sort == character)
				return (true);
	}
	return (false);
}

static bool
follows_grammar(const smlm_rows_name_t *name)
{
	for (uint32_t i = 0; i < name->length; i++)
		if (!may_stand(name->text[i], i == 0))
			return (false);
	return (true);
}

static bool
same_name(const smlm_rows_name_t *a, const smlm_rows_name_t *b)
{
	return (a->length == b->length &&
	    __builtin_memcmp(a->text, b->text, a->length) == 0);
}

static bool
is_text(const smlm_rows_name_t *name, const char *text, uint32_t length)
{
	return (name->length == length &&
	    __builtin_memcmp(name->text, text, length) == 0);
}

/*
 * Whether column i of head has the name of a column before it, or one of the two that
 * each file made of rows has for its own columns.
 */
static bool
is_taken(const smlm_rows_head_t *head, uint32_t i)
{
	const smlm_rows_name_t *name = &head->columns[i];

	for (uint32_t before = 0; before < i; before++)
		if (same_name(name, &head->columns[before]))
			return (true);
	return (is_text(name, SMLM_ROWS_START_COLUMN,
	    sizeof(SMLM_ROWS_START_COLUMN) - 1) ||
	    is_text(name, SMLM_ROWS_SECONDS_COLUMN,
	    sizeof(SMLM_ROWS_SECONDS_COLUMN) - 1));
}

/*
 * Reads the name at byte *at of page, and moves *at behind it.  Each of a head's names is
 * bounded before the next is looked for, so all of them lie within the page.
 */
static bool
read_name(const smlm_rows_page_t *page, uint32_t *at, smlm_rows_name_t *name)
{
	name->length = page->bytes[*at];
	name->text = &page->bytes[*at + 1];
#ifndef SMLM_ROWS_SEED_LENGTH_UNBOUNDED
	if (name->length > SMLM_ROWS_NAME_BYTES)
		return (false);
#else
	/* Seeded fault: a length is used before it is bounded. */
#endif
	if (name->length == 0 || !follows_grammar(name))
		return (false);
	*at += 1 + name->length;
	return (true);
}

bool
smlm_rows_read_head(const smlm_rows_page_t *page, smlm_rows_head_t *head)
{
	smlm_rows_head_fields_t states;
	smlm_rows_head_t found = { 0 };
	uint32_t at = SMLM_ROWS_HEAD_SIZE;

	smlm_rows_get_head(page->bytes, &states);
	if (states.layout != SMLM_ROWS_PAGE_LAYOUT_HEAD ||
	    !smlm_rows_is_whole(page))
		return (false);
	if (states.columns == 0 || states.columns > SMLM_ROWS_COLUMNS_MOST)
		return (false);

	found.column_count = states.columns;
	found.number = states.number;
	if (!read_name(page, &at, &found.project))
		return (false);
	if (!read_name(page, &at, &found.table))
		return (false);
	for (uint32_t i = 0; i < found.column_count; i++) {
		if (!read_name(page, &at, &found.columns[i]))
			return (false);
		if (is_taken(&found, i))
			return (false);
	}
	*head = found;
	return (true);
}

static bool
same_table(const smlm_rows_head_t *a, const smlm_rows_head_t *b)
{
	if (!same_name(&a->project, &b->project) ||
	    !same_name(&a->table, &b->table) ||
	    a->column_count != b->column_count)
		return (false);
	for (uint32_t i = 0; i < a->column_count; i++)
		if (!same_name(&a->columns[i], &b->columns[i]))
			return (false);
	return (true);
}

/* ---- a page of rows ---- */

static uint32_t
row_bytes(uint32_t columns)
{
	return (SMLM_ROWS_ROW_SIZE + columns * SMLM_ROWS_NUMBER_BYTES);
}

bool
smlm_rows_read_rows(const smlm_rows_page_t *page, smlm_rows_rows_fields_t *states)
{
	smlm_rows_full_page_info_t full;
	smlm_rows_rows_fields_t found;

	smlm_rows_get_rows(page->bytes, &found);
	if (found.layout != SMLM_ROWS_PAGE_LAYOUT_ROWS || !smlm_rows_is_whole(page))
		return (false);
	if (!smlm_rows_full_page_lookup(found.columns, &full))
		return (false);
#ifndef SMLM_ROWS_SEED_COUNT_UNBOUNDED
	if (found.count == 0 || found.count > full.rows)
		return (false);
#else
	/* Seeded fault: a count is used before it is bounded. */
#endif
	/* So the time of a row behind the first fits 64 bits too. */
	if (found.time > INT64_MAX)
		return (false);

	*states = found;
	return (true);
}

/* Whether page is rows of the table of head, which is its own unit's. */
static bool
read_under(const smlm_rows_head_t *head, const smlm_rows_page_t *page,
    smlm_rows_rows_fields_t *states)
{
	smlm_rows_rows_fields_t found;

	if (!smlm_rows_read_rows(page, &found))
		return (false);
#ifndef SMLM_ROWS_SEED_WIDTH_UNREAD
	if (found.columns != head->column_count)
#else
	/* Seeded fault: rows of any width are read under a head. */
	if (head->column_count == 0)
#endif
		return (false);
	*states = found;
	return (true);
}

/* ---- a range ---- */

static const smlm_rows_page_t *
unit_at(const smlm_rows_range_t *range, uint32_t unit)
{
	return (&range->pages[unit * SMLM_ROWS_UNIT_PAGES]);
}

static bool
holds_whole_page(const smlm_rows_page_t *unit)
{
	for (uint32_t i = 0; i < SMLM_ROWS_UNIT_PAGES; i++)
		if (smlm_rows_is_whole(&unit[i]))
			return (true);
	return (false);
}

uint32_t
smlm_rows_units_used(const smlm_rows_range_t *range)
{
	uint32_t used = range->units;

	while (used > 0 && !holds_whole_page(unit_at(range, used - 1)))
		used--;
	return (used);
}

static uint32_t
passed_over_in(const smlm_rows_page_t *unit)
{
	smlm_rows_rows_fields_t states;
	smlm_rows_head_t head;
	const bool has_head = smlm_rows_read_head(&unit[0], &head);
	uint32_t count = has_head || is_erased(&unit[0]) ? 0 : 1;

	for (uint32_t i = 1; i < SMLM_ROWS_UNIT_PAGES; i++) {
		if (is_erased(&unit[i]))
			continue;
		if (!has_head || !read_under(&head, &unit[i], &states))
			count++;
	}
	return (count);
}

uint32_t
smlm_rows_passed_over(const smlm_rows_range_t *range)
{
	uint32_t count = 0;

	for (uint32_t unit = 0; unit < range->units; unit++)
		count += passed_over_in(unit_at(range, unit));
	return (count);
}

/* ---- the walk ---- */

smlm_rows_walk_t
smlm_rows_walk(const smlm_rows_range_t *range)
{
	return ((smlm_rows_walk_t){
		.range = *range,
		.next_page = range->units * SMLM_ROWS_UNIT_PAGES,
	});
}

static bool
is_named_before(const smlm_rows_range_t *range, uint32_t unit,
    const smlm_rows_head_t *head)
{
	smlm_rows_head_t other;

	for (uint32_t before = 0; before < unit; before++)
		if (smlm_rows_read_head(unit_at(range, before), &other) &&
		    same_table(&other, head))
			return (true);
	return (false);
}

bool
smlm_rows_next_table(smlm_rows_walk_t *walk)
{
	const smlm_rows_range_t range = walk->range;
	uint32_t unit = walk->next_table_unit;
	smlm_rows_head_t head;

	while (unit < range.units &&
	    (!smlm_rows_read_head(unit_at(&range, unit), &head) ||
	    is_named_before(&range, unit, &head)))
		unit++;

	*walk = smlm_rows_walk(&range);
	if (unit == range.units) {
		walk->next_table_unit = unit;
		return (false);
	}
	walk->table = head;
	walk->next_table_unit = unit + 1;
	walk->next_page = unit * SMLM_ROWS_UNIT_PAGES;
	return (true);
}

/*
 * Whether unit, whose head the walk has if it has one, goes on with the start of the unit
 * before it, which had a head of number_before if had_head.
 */
static bool
goes_on(const smlm_rows_walk_t *walk, uint32_t unit, bool had_head,
    uint32_t number_before)
{
#ifndef SMLM_ROWS_SEED_MISSING_HEAD_CROSSED
	if (!had_head || !walk->has_head)
		return (false);
#else
	/* Seeded fault: a start goes on across a unit without a head. */
	if (had_head && !walk->has_head)
		return (true);
#endif
#ifndef SMLM_ROWS_SEED_JOINED_BY_NUMBER_ALONE
	/* The unit states its own place. */
	if (walk->head.number == unit + 1)
#else
	/* Seeded fault: a unit that states its own place goes on with what is before it. */
	if (unit == 0)
#endif
		return (false);
	return (walk->head.number == number_before);
}

/* Judges unit, which the walk comes to, by its first page. */
static void
enter_unit(smlm_rows_walk_t *walk, uint32_t unit)
{
	const bool had_head = walk->has_head;
	const uint32_t number_before = walk->head.number;

	walk->has_head = smlm_rows_read_head(unit_at(&walk->range, unit), &walk->head);
#ifdef SMLM_ROWS_SEED_HEAD_CARRIED
	/* Seeded fault: a unit without a head has that of the unit before. */
	walk->has_head = walk->has_head || had_head;
#endif
	if (!goes_on(walk, unit, had_head, number_before))
		walk->start_unit = unit;
	walk->is_of_table = walk->has_head && same_table(&walk->head, &walk->table);
}

/* Hands out the rows of page from now on, in the start of the unit that it lies in. */
static void
open_page(smlm_rows_walk_t *walk, const smlm_rows_page_t *page)
{
	if (walk->start == 0 || walk->row_start_unit != walk->start_unit) {
		walk->start++;
		walk->row_start_unit = walk->start_unit;
		walk->rows_added = 0;
	}
	walk->missing = walk->states.before > walk->rows_added ?
	    walk->states.before - walk->rows_added : 0;
	walk->rows_added = (uint64_t)walk->states.before + walk->states.count;

	walk->next_row = &page->bytes[SMLM_ROWS_ROWS_SIZE];
	walk->rows_left = walk->states.count;
}

/* Opens the table's next page of rows; false if there is none. */
static bool
open_next_page(smlm_rows_walk_t *walk)
{
	const uint32_t pages = walk->range.units * SMLM_ROWS_UNIT_PAGES;

	while (walk->next_page < pages) {
		const smlm_rows_page_t *page = &walk->range.pages[walk->next_page];
		const uint32_t place = walk->next_page % SMLM_ROWS_UNIT_PAGES;

		if (place == 0)
			enter_unit(walk, walk->next_page / SMLM_ROWS_UNIT_PAGES);
		walk->next_page++;
		if (place == 0 || !walk->is_of_table ||
		    !read_under(&walk->head, page, &walk->states))
			continue;
		open_page(walk, page);
		return (true);
	}
	return (false);
}

bool
smlm_rows_next_row(smlm_rows_walk_t *walk, smlm_rows_row_t *row)
{
	const uint8_t *number;
	smlm_rows_row_fields_t states;

	if (walk->rows_left == 0 && !open_next_page(walk))
		return (false);

	smlm_rows_get_row(walk->next_row, &states);
	*row = (smlm_rows_row_t){
		.ms = walk->states.time + states.later,
		.missing = walk->missing,
		.start = walk->start,
	};
	number = walk->next_row + SMLM_ROWS_ROW_SIZE;
	for (uint32_t i = 0; i < walk->states.columns; i++) {
		row->numbers[i] = (int32_t)(uint32_t)smlm_rows_get_le(number,
		    SMLM_ROWS_NUMBER_BYTES);
		number += SMLM_ROWS_NUMBER_BYTES;
	}

	walk->next_row += row_bytes(walk->states.columns);
	walk->rows_left--;
	walk->missing = 0;
	return (true);
}
