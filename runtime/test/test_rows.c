/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The reader of the log of rows: the pages that spec/rows judges, and ranges of a few
 * units, whose rows come by table, start and time whatever lies between them.
 */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fuzz_rows.h"
#include "kept_bytes.h"
#include "rows.h"
#include "rows_bytes.h"
#include "smlm_rows_vectors.h"
#include "unit.h"

enum {
	PAGE_CASES = sizeof(smlm_rows_page_cases) / sizeof(smlm_rows_page_cases[0]),
	UNIT_CASES = sizeof(smlm_rows_unit_cases) / sizeof(smlm_rows_unit_cases[0]),
	PAGES = SMLM_ROWS_UNIT_PAGES,
};

static const char *const climate[] = { "logger", "readings", "temperature", "humidity" };
static const char *const garden[] = { "garden", "readings", "temperature", "humidity" };
/* Each of these differs from the first in one name alone. */
static const char *const outdoors[] = { "logger", "outdoors", "temperature", "humidity" };
static const char *const pressure[] = { "logger", "readings", "temperature", "pressure" };
static const char *const motion[] = { "logger", "readings", "x", "y", "z" };

/* ---- a range ---- */

/* An erased range of exactly its units, so that the sanitizer sees a read behind it. */
static smlm_rows_page_t *
erased(uint32_t units)
{
	const size_t bytes = (size_t)units * PAGES * sizeof(smlm_rows_page_t);
	smlm_rows_page_t *pages = smlm_unit_alloc(bytes);

	memset(pages, SMLM_ROWS_FILL_BYTE, bytes);
	return (pages);
}

static smlm_rows_page_t *
page_at(smlm_rows_page_t *pages, uint32_t unit, uint32_t page)
{
	return (&pages[unit * PAGES + page]);
}

static void
put_head(smlm_rows_page_t *pages, uint32_t unit, uint32_t number,
    const char *const *names, uint32_t count)
{
	rows_bytes_head(page_at(pages, unit, 0), number, names, count);
}

#define	PUT_HEAD(pages, unit, number, names)				\
	put_head((pages), (unit), (number), (names),			\
	    sizeof(names) / sizeof((names)[0]))

/*
 * Writes a page of count rows a second apart, of which row i has the number first + i in
 * each column.
 */
static void
put_rows(smlm_rows_page_t *page, uint32_t columns, uint32_t before, int32_t first,
    uint32_t count)
{
	rows_bytes_begin(page, columns, before, 1000u * before);
	for (uint32_t i = 0; i < count; i++) {
		const int32_t n = first + (int32_t)i;
		const int32_t numbers[SMLM_ROWS_COLUMNS_MOST] = { n, n, n, n, n, n, n, n };

		rows_bytes_add(page, 1000 * i, numbers);
	}
}

/* The rows of the walk's table, each as START:NUMBER, with +MISSING before it if any. */
static void
list_rows(smlm_rows_walk_t *walk, char *text, size_t size)
{
	smlm_rows_row_t row;
	size_t used = 0;

	text[0] = '\0';
	while (smlm_rows_next_row(walk, &row)) {
		if (row.missing != 0)
			used += (size_t)snprintf(text + used, size - used, "+%llu ",
			    (unsigned long long)row.missing);
		used += (size_t)snprintf(text + used, size - used, "%u:%d ", row.start,
		    row.numbers[0]);
		if (used >= size)
			abort();
	}
}

/* Checks that the range has exactly these tables, each with these rows. */
static void
check_tables(smlm_unit_t *unit, const smlm_rows_page_t *pages, uint32_t units,
    const char *const *tables, uint32_t count)
{
	const smlm_rows_range_t range = { .pages = pages, .units = units };
	smlm_rows_walk_t walk = smlm_rows_walk(&range);
	char text[1024];

	for (uint32_t i = 0; i < count; i++) {
		SMLM_CHECK(unit, smlm_rows_next_table(&walk));
		list_rows(&walk, text, sizeof(text));
		if (strcmp(text, tables[i]) != 0) {
			fprintf(stderr, "table %u: got \"%s\", want \"%s\"\n", i, text,
			    tables[i]);
			smlm_unit_fail(unit, __FILE__, __LINE__, "the table's rows");
			return;
		}
	}
	SMLM_CHECK(unit, !smlm_rows_next_table(&walk));
}

#define	CHECK_TABLES(unit, pages, units, ...) do {			\
	const char *const due[] = { __VA_ARGS__ };			\
									\
	check_tables((unit), (pages), (units), due,			\
	    sizeof(due) / sizeof(due[0]));				\
	if (smlm_unit_failed(unit))					\
		return;							\
} while (0)

static uint32_t
passed_over(const smlm_rows_page_t *pages, uint32_t units)
{
	return (smlm_rows_passed_over(
	    &(smlm_rows_range_t){ .pages = pages, .units = units }));
}

static uint32_t
units_used(const smlm_rows_page_t *pages, uint32_t units)
{
	return (smlm_rows_units_used(
	    &(smlm_rows_range_t){ .pages = pages, .units = units }));
}

/* ---- the pages of the specification ---- */

static bool
name_is(const smlm_rows_name_t *name, const char *text)
{
	return (name->length == strlen(text) &&
	    memcmp(name->text, text, name->length) == 0);
}

static void
check_head(smlm_unit_t *unit, const smlm_rows_page_case_t *want,
    const smlm_rows_head_t *head)
{
	SMLM_CHECK_EQ(unit, head->number, want->number);
	SMLM_CHECK_EQ(unit, head->column_count, want->columns);
	SMLM_CHECK(unit, name_is(&head->project, want->names[0]));
	SMLM_CHECK(unit, name_is(&head->table, want->names[1]));
	for (uint32_t i = 0; i < want->columns; i++)
		SMLM_CHECK(unit, name_is(&head->columns[i], want->names[2 + i]));
}

static void
check_reading(smlm_unit_t *unit, const smlm_rows_page_case_t *want)
{
	smlm_rows_page_t *page = smlm_unit_alloc(sizeof(*page));
	smlm_rows_rows_fields_t states = { 0 };
	smlm_rows_head_t head = { 0 };

	memcpy(page->bytes, want->bytes, sizeof(page->bytes));
	SMLM_CHECK_EQ(unit, smlm_kept_page_is_whole(page),
	    want->reading != SMLM_ROWS_READS_AS_BROKEN);
	SMLM_CHECK_EQ(unit, smlm_rows_read_head(page, &head),
	    want->reading == SMLM_ROWS_READS_AS_HEAD);
	SMLM_CHECK_EQ(unit, smlm_rows_read_rows(page, &states),
	    want->reading == SMLM_ROWS_READS_AS_ROWS);
	if (want->reading == SMLM_ROWS_READS_AS_HEAD) {
		check_head(unit, want, &head);
		return;
	}
	SMLM_CHECK_EQ(unit, head.column_count, 0);
	SMLM_CHECK_EQ(unit, states.count, want->count);
	SMLM_CHECK_EQ(unit, states.before, want->before);
	SMLM_CHECK(unit, states.time == want->time);
}

static void
test_pages(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < PAGE_CASES; i++) {
		check_reading(unit, &smlm_rows_page_cases[i]);
		if (smlm_unit_failed(unit)) {
			fprintf(stderr, "page %s\n", smlm_rows_page_cases[i].name);
			return;
		}
	}
}

/* A range of one unit, of the head and the rows that two cases state. */
static smlm_rows_page_t *
unit_of(const smlm_rows_page_case_t *head, const smlm_rows_page_case_t *rows)
{
	smlm_rows_page_t *pages = erased(1);

	memcpy(pages[0].bytes, head->bytes, sizeof(head->bytes));
	memcpy(pages[1].bytes, rows->bytes, sizeof(rows->bytes));
	return (pages);
}

static void
check_rows(smlm_unit_t *unit, smlm_rows_walk_t *walk,
    const smlm_rows_page_case_t *want)
{
	smlm_rows_row_t row;

	for (uint32_t i = 0; i < want->count; i++) {
		SMLM_CHECK(unit, smlm_rows_next_row(walk, &row));
		SMLM_CHECK(unit, row.ms == want->time + want->rows[i].later);
		SMLM_CHECK_EQ(unit, row.start, 1);
		SMLM_CHECK(unit, row.missing == (i == 0 ? want->before : 0));
		SMLM_CHECK(unit, memcmp(row.numbers, want->rows[i].numbers,
		    sizeof(row.numbers)) == 0);
	}
}

/* Rows are read under their own head alone, with the numbers that the page spells. */
static void
test_units(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < UNIT_CASES; i++) {
		const smlm_rows_page_case_t *head =
		    &smlm_rows_page_cases[smlm_rows_unit_cases[i].head];
		const smlm_rows_page_case_t *rows =
		    &smlm_rows_page_cases[smlm_rows_unit_cases[i].rows];
		const smlm_rows_page_t *pages = unit_of(head, rows);
		const smlm_rows_range_t range = { .pages = pages, .units = 1 };
		smlm_rows_walk_t walk = smlm_rows_walk(&range);
		const bool has_table = smlm_rows_next_table(&walk);
		smlm_rows_row_t row;

		if (smlm_rows_unit_cases[i].is_read) {
			SMLM_CHECK(unit, has_table);
			check_rows(unit, &walk, rows);
		}
		if (smlm_unit_failed(unit) || smlm_rows_next_row(&walk, &row)) {
			smlm_unit_fail(unit, __FILE__, __LINE__,
			    smlm_rows_unit_cases[i].name);
			return;
		}
	}
}

/* A length that would end behind the page, in a page that nothing follows. */
static void
test_length_past_the_page(smlm_unit_t *unit)
{
	smlm_rows_page_t *page = smlm_unit_alloc(sizeof(*page));
	smlm_rows_head_t head;

	rows_bytes_head(page, 1, climate, 4);
	memset(page->bytes + SMLM_ROWS_HEAD_SIZE, 'a',
	    sizeof(page->bytes) - SMLM_ROWS_HEAD_SIZE);
	page->bytes[SMLM_ROWS_HEAD_SIZE] = UINT8_MAX;
	kept_bytes_seal(page);
	SMLM_CHECK(unit, smlm_kept_page_is_whole(page));
	SMLM_CHECK(unit, !smlm_rows_read_head(page, &head));
}

/* A count whose rows would end behind the range. */
static void
test_count_past_the_range(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(1);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 15), 2, 0, 7, 1);
	page_at(pages, 0, 15)->bytes[SMLM_ROWS_ROWS_COUNT_OFFSET + 1] = UINT8_MAX;
	kept_bytes_seal(page_at(pages, 0, 15));
	CHECK_TABLES(unit, pages, 1, "");
	SMLM_CHECK_EQ(unit, passed_over(pages, 1), 1);
}

/* A byte of zero ends the lists of a name's characters, and is none of them. */
static void
test_zero_in_a_name(smlm_unit_t *unit)
{
	smlm_rows_page_t *page = smlm_unit_alloc(sizeof(*page));
	smlm_rows_head_t head;

	for (uint32_t i = 1; i <= 2; i++) {
		rows_bytes_head(page, 1, climate, 4);
		page->bytes[SMLM_ROWS_HEAD_SIZE + i] = 0;
		kept_bytes_seal(page);
		SMLM_CHECK(unit, smlm_kept_page_is_whole(page));
		SMLM_CHECK(unit, !smlm_rows_read_head(page, &head));
	}
}

/* ---- units behind one another ---- */

/* The last page's write was cut: the pages before it stay, and it is counted. */
static void
test_torn_last_page(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(2);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	put_rows(page_at(pages, 0, 2), 2, 1, 11, 2);
	put_rows(page_at(pages, 0, 3), 2, 3, 13, 4);
	page_at(pages, 0, 3)->bytes[40] ^= 1;
	CHECK_TABLES(unit, pages, 2, "1:10 1:11 1:12 ");
	SMLM_CHECK_EQ(unit, passed_over(pages, 2), 1);
	SMLM_CHECK_EQ(unit, units_used(pages, 2), 1);
}

/*
 * A unit without its head between two good ones of one start: its rows are of no table,
 * and the start ends there, since nothing says that the third unit goes on with the first.
 */
static void
test_missing_head(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(3);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	PUT_HEAD(pages, 1, 1, climate);
	page_at(pages, 1, 0)->bytes[30] ^= 1;
	put_rows(page_at(pages, 1, 1), 2, 1, 20, 1);
	PUT_HEAD(pages, 2, 1, climate);
	put_rows(page_at(pages, 2, 1), 2, 2, 30, 1);
	CHECK_TABLES(unit, pages, 3, "1:10 +2 2:30 ");
	SMLM_CHECK_EQ(unit, passed_over(pages, 3), 2);
}

/* Two starts side by side, the first of two units; a damaged page shows as rows missing. */
static void
test_two_starts(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(4);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	put_rows(page_at(pages, 0, 2), 2, 1, 11, 2);
	PUT_HEAD(pages, 1, 1, climate);
	put_rows(page_at(pages, 1, 2), 2, 7, 17, 2);
	PUT_HEAD(pages, 2, 3, climate);
	put_rows(page_at(pages, 2, 1), 2, 0, 20, 1);
	put_rows(page_at(pages, 2, 2), 2, 4, 24, 1);
	CHECK_TABLES(unit, pages, 4, "1:10 1:11 1:12 +4 1:17 1:18 2:20 +3 2:24 ");
	SMLM_CHECK_EQ(unit, passed_over(pages, 4), 0);
	SMLM_CHECK_EQ(unit, units_used(pages, 4), 3);
}

/* Foreign bytes state the number of the start behind them, which begins all the same. */
static void
test_number_stated_before(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(3);

	PUT_HEAD(pages, 0, 2, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	PUT_HEAD(pages, 1, 2, climate);
	put_rows(page_at(pages, 1, 1), 2, 0, 20, 1);
	PUT_HEAD(pages, 2, 2, climate);
	put_rows(page_at(pages, 2, 1), 2, 1, 21, 1);
	CHECK_TABLES(unit, pages, 3, "1:10 2:20 2:21 ");
}

/* Foreign heads of two numbers, of which neither is its unit's place, are two starts. */
static void
test_another_number(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(2);

	PUT_HEAD(pages, 0, 7, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	PUT_HEAD(pages, 1, 8, climate);
	put_rows(page_at(pages, 1, 1), 2, 0, 20, 1);
	CHECK_TABLES(unit, pages, 2, "1:10 2:20 ");
}

/* One name makes another table: the project's, the table's, or a column's. */
static void
test_names_of_tables(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(4);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	PUT_HEAD(pages, 1, 2, garden);
	put_rows(page_at(pages, 1, 1), 2, 0, 20, 1);
	PUT_HEAD(pages, 2, 3, outdoors);
	put_rows(page_at(pages, 2, 1), 2, 0, 30, 1);
	PUT_HEAD(pages, 3, 4, pressure);
	put_rows(page_at(pages, 3, 1), 2, 0, 40, 1);
	CHECK_TABLES(unit, pages, 4, "1:10 ", "1:20 ", "1:30 ", "1:40 ");
}

/* Two programs and two lists of columns; a start without a row is none of its table's. */
static void
test_tables(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(7);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	PUT_HEAD(pages, 1, 2, garden);
	put_rows(page_at(pages, 1, 1), 2, 0, 20, 2);
	PUT_HEAD(pages, 2, 3, climate);
	PUT_HEAD(pages, 3, 4, motion);
	put_rows(page_at(pages, 3, 1), 3, 0, 30, 1);
	put_rows(page_at(pages, 3, 2), 2, 1, 31, 1);
	PUT_HEAD(pages, 4, 5, climate);
	put_rows(page_at(pages, 4, 1), 2, 0, 40, 1);
	PUT_HEAD(pages, 5, 5, climate);
	put_rows(page_at(pages, 5, 1), 2, 1, 41, 1);
	CHECK_TABLES(unit, pages, 7, "1:10 2:40 2:41 ", "1:20 1:21 ", "1:30 ");
	SMLM_CHECK_EQ(unit, passed_over(pages, 7), 1);
}

/* Foreign heads of one number: each table has the start, and the walk of none is lost. */
static void
test_start_of_two_tables(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(5);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, 0, 10, 1);
	PUT_HEAD(pages, 1, 9, garden);
	put_rows(page_at(pages, 1, 1), 2, 0, 20, 1);
	PUT_HEAD(pages, 2, 9, climate);
	put_rows(page_at(pages, 2, 1), 2, 0, 30, 1);
	PUT_HEAD(pages, 3, 9, garden);
	put_rows(page_at(pages, 3, 1), 2, 1, 21, 1);
	CHECK_TABLES(unit, pages, 5, "1:10 2:30 ", "1:20 1:21 ");
}

/* Counts that only foreign bytes claim: no sum wraps, and fewer rows are none missing. */
static void
test_greatest_counts(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(1);

	PUT_HEAD(pages, 0, 1, climate);
	put_rows(page_at(pages, 0, 1), 2, UINT32_MAX, 10, 2);
	put_rows(page_at(pages, 0, 2), 2, 3, 20, 1);
	put_rows(page_at(pages, 0, 3), 2, 6, 30, 1);
	CHECK_TABLES(unit, pages, 1, "+4294967295 1:10 1:11 1:20 +2 1:30 ");
}

/* Any whole page keeps its unit from an erase, and a page that is not whole none. */
static void
test_units_used(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased(3);

	SMLM_CHECK_EQ(unit, units_used(pages, 0), 0);
	SMLM_CHECK_EQ(unit, units_used(pages, 3), 0);
	page_at(pages, 2, 0)->bytes[9] = 0;
	SMLM_CHECK_EQ(unit, units_used(pages, 3), 0);
	memset(page_at(pages, 1, 15)->bytes, 0x5a, SMLM_ROWS_PAGE_BYTES);
	kept_bytes_seal(page_at(pages, 1, 15));
	SMLM_CHECK_EQ(unit, units_used(pages, 3), 2);
	SMLM_CHECK_EQ(unit, passed_over(pages, 3), 2);
	PUT_HEAD(pages, 2, 3, climate);
	SMLM_CHECK_EQ(unit, units_used(pages, 3), 3);
	CHECK_TABLES(unit, pages, 3, "");
}

/* ---- the fuzz target's findings ---- */

static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1u << 16];
	char path[1024];
	struct dirent *entry;
	FILE *file;
	DIR *dir = opendir(SMLM_FUZZ_ROWS_FINDINGS);
	int n;

	SMLM_CHECK(unit, dir != NULL);
	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.' || strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(path, sizeof(path), "%s/%s", SMLM_FUZZ_ROWS_FINDINGS,
		    entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "rb")) == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__, entry->d_name);
			continue;
		}
		smlm_fuzz_rows(input, fread(input, 1, sizeof(input), file));
		fclose(file);
	}
	closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_pages),
	SMLM_UNIT_CASE(test_units),
	SMLM_UNIT_CASE(test_length_past_the_page),
	SMLM_UNIT_CASE(test_count_past_the_range),
	SMLM_UNIT_CASE(test_zero_in_a_name),
	SMLM_UNIT_CASE(test_torn_last_page),
	SMLM_UNIT_CASE(test_missing_head),
	SMLM_UNIT_CASE(test_two_starts),
	SMLM_UNIT_CASE(test_number_stated_before),
	SMLM_UNIT_CASE(test_another_number),
	SMLM_UNIT_CASE(test_names_of_tables),
	SMLM_UNIT_CASE(test_tables),
	SMLM_UNIT_CASE(test_start_of_two_tables),
	SMLM_UNIT_CASE(test_greatest_counts),
	SMLM_UNIT_CASE(test_units_used),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
