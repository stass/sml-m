/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the fuzz target of the reader of rows into the directory its
 * argument names: whole units of two starts and two tables, and pages that pass the check
 * and are wrong inside or out of their place.
 */

#include <stdio.h>
#include <string.h>

#include "fuzz_rows.h"
#include "rows_bytes.h"

enum { PAGES = 16 };

static const char *const climate[] = { "logger", "readings", "temperature", "humidity" };
static const char *const motion[] = { "logger", "readings", "x", "y", "z" };

/* A page of the input, and its place in the range. */
typedef struct placed {
	uint8_t			place;
	smlm_rows_page_t	page;
} placed_t;

static_assert(sizeof(placed_t) == 1 + SMLM_ROWS_PAGE_BYTES);

/* Writes count pages to dir/name; gives 0, or 1 when it cannot. */
static int
write_seed(const char *dir, const char *name, uint8_t mode, const placed_t *pages,
    size_t count)
{
	char path[1024];
	FILE *file;
	int n = snprintf(path, sizeof(path), "%s/%s", dir, name);

	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_rows_seeds: cannot write %s\n", name);
		return (1);
	}
	if (fwrite(&mode, 1, 1, file) != 1 ||
	    fwrite(pages, sizeof(*pages), count, file) != count) {
		fclose(file);
		return (1);
	}
	return (fclose(file) != 0);
}

static placed_t
head_of(uint32_t unit, uint32_t number, const char *const *names, uint32_t count)
{
	placed_t placed = { .place = (uint8_t)(unit * PAGES) };

	rows_bytes_head(&placed.page, number, names, count);
	return (placed);
}

/* A page of three rows, which their start added behind before others. */
static placed_t
rows_of(uint32_t unit, uint32_t page, uint32_t columns, uint32_t before)
{
	static const int32_t numbers[SMLM_ROWS_COLUMNS_MOST] = { 21, 40, -3 };
	placed_t placed = { .place = (uint8_t)(unit * PAGES + page) };

	rows_bytes_begin(&placed.page, columns, before, 60000);
	for (uint32_t i = 0; i < 3; i++)
		rows_bytes_add(&placed.page, 1000 * i, numbers);
	return (placed);
}

int
main(int argc, char **argv)
{
	placed_t pages[8];
	int failed = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_rows_seeds DIR\n");
		return (2);
	}
	pages[0] = head_of(0, 1, climate, 4);
	pages[1] = rows_of(0, 1, 2, 0);
	pages[2] = head_of(1, 1, climate, 4);
	pages[3] = rows_of(1, 1, 2, 1);
	pages[4] = head_of(2, 3, motion, 5);
	pages[5] = rows_of(2, 1, 3, 0);
	pages[6] = head_of(3, 4, climate, 4);
	pages[7] = rows_of(3, 2, 2, 5);
	failed |= write_seed(argv[1], "three_starts_two_tables",
	    SMLM_FUZZ_ROWS_AS_IT_IS, pages, 8);

	/* The number of the second unit stands before it, and behind a missing head. */
	pages[0] = head_of(0, 2, climate, 4);
	pages[2] = head_of(1, 2, climate, 4);
	pages[4] = rows_of(2, 1, 2, 2);
	pages[5] = head_of(3, 2, climate, 4);
	pages[6] = rows_of(3, 1, 2, 3);
	failed |= write_seed(argv[1], "number_before_and_no_head",
	    SMLM_FUZZ_ROWS_AS_IT_IS, pages, 7);

	pages[0] = rows_of(0, 0, 2, 0);
	pages[1] = head_of(0, 1, climate, 4);
	pages[1].place = 1;
	failed |= write_seed(argv[1], "out_of_their_places", SMLM_FUZZ_ROWS_AS_IT_IS,
	    pages, 2);

	/* But for the layout a page of rows, and but for it a head. */
	pages[0] = head_of(0, 1, climate, 4);
	pages[1] = rows_of(0, 1, 2, 0);
	pages[1].page.bytes[4] = 3;
	pages[2] = head_of(1, 2, climate, 4);
	pages[2].page.bytes[4] = 3;
	pages[3] = rows_of(1, 1, 2, 0);
	failed |= write_seed(argv[1], "other_layouts", SMLM_FUZZ_ROWS_CHECKED, pages, 4);

	/* Numbers that differ, and neither is its unit's place. */
	pages[0] = head_of(0, 7, climate, 4);
	pages[1] = rows_of(0, 1, 2, 0);
	pages[2] = head_of(1, 8, climate, 4);
	pages[3] = rows_of(1, 1, 2, 0);
	failed |= write_seed(argv[1], "another_number", SMLM_FUZZ_ROWS_AS_IT_IS, pages, 4);

	pages[0] = head_of(0, 1, climate, 4);
	pages[1] = rows_of(0, 1, 2, UINT32_MAX);
	memset(&pages[1].page.bytes[12], 0xff, 7);
	pages[1].page.bytes[19] = 0x7f;
	memset(&pages[1].page.bytes[20], 0xff, 4);
	pages[2] = rows_of(0, 2, 2, 0);
	pages[2].page.bytes[6] = 17;
	pages[3] = rows_of(0, 3, 3, 0);
	failed |= write_seed(argv[1], "greatest_counts", SMLM_FUZZ_ROWS_SEALED, pages, 4);

	/* A name of 24 characters, one more than a name may have. */
	pages[0] = head_of(0, 1,
	    (const char *const[]){ "a", "abcdefghijklmnopqrstuvwx", "c" }, 3);
	pages[1] = head_of(1, 1, (const char *const[]){ "a", "b", "seconds" }, 3);
	pages[2] = head_of(2, 1, (const char *const[]){ "a", "b", "c", "c" }, 4);
	pages[3] = head_of(3, 1, (const char *const[]){ "a", "b", "c" }, 3);
	pages[3].page.bytes[5] = UINT8_MAX;
	failed |= write_seed(argv[1], "names_refused", SMLM_FUZZ_ROWS_SEALED, pages, 4);
	return (failed);
}
