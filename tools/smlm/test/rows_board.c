/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the board's check of rows (tools/board/rp2040_rows.rb) asks of smlm's own code, and
 * it sends nothing to a board itself:
 *
 *	rows_board read BUS ADDRESS FIRST COUNT FILE
 *	rows_board erase BUS ADDRESS UNIT
 *		the words of the command for picotool (picotool.h), one to a line;
 *	rows_board rows FILE
 *		the rows in a range that was read into FILE (rows.h): of each table a line
 *		"table PROJECT TABLE COLUMN...", and its rows as START,MS,MISSING,NUMBER...;
 *		at the end "passed over N", the pages that are neither erased nor read.
 *
 * It ends with 1 and says "refused" where there is no such command, or no such range.
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "picotool.h"
#include "rows.h"
#include "smlm_slot.h"

enum {
	UNITS = SMLM_SLOT_RP2040_ROWS_UNITS,
	PAGES = UNITS * SMLM_ROWS_UNIT_PAGES,
};

static smlm_rows_page_t	pages[PAGES + 1];

static_assert(PAGES * sizeof(pages[0]) == SMLM_SLOT_RP2040_ROWS_BYTES);

/* The number of text, or what no range has a unit of. */
static uint32_t
number(const char *text)
{
	char *end;
	const unsigned long value = strtoul(text, &end, 10);

	return (*text == '\0' || *end != '\0' || value > UINT32_MAX ?
	    UINT32_MAX : (uint32_t)value);
}

static bool
command(int argc, char **argv)
{
	const usb_device_t device = { .product = USB_PRODUCT_LOADER,
	    .bus = (uint8_t)number(argv[2]),
	    .address = (uint8_t)number(argv[3]) };
	picotool_command_t c;

	if (number(argv[2]) > UINT8_MAX || number(argv[3]) > UINT8_MAX)
		return (false);
	if (strcmp(argv[1], "read") == 0 && argc == 7) {
		if (!picotool_read_rows(&c, &device, number(argv[4]),
		    number(argv[5]), argv[6]))
			return (false);
	} else if (strcmp(argv[1], "erase") != 0 || argc != 5 ||
	    !picotool_erase_rows(&c, &device, number(argv[4])))
		return (false);
	for (size_t i = 0; i < c.count; i++)
		puts(c.argv[i]);
	return (true);
}

static void
say_name(const char *before, smlm_rows_name_t name)
{
	printf("%s%.*s", before, (int)name.length, (const char *)name.text);
}

static bool
rows(const char *path)
{
	const smlm_rows_range_t range = { .pages = pages, .units = UNITS };
	smlm_rows_walk_t walk;
	smlm_rows_row_t row;
	FILE *const f = fopen(path, "rb");
	size_t bytes;

	if (f == NULL)
		return (false);
	/* A page more than the range has, so that a longer file is seen. */
	bytes = fread(pages, 1, sizeof(pages), f);
	fclose(f);
	if (bytes != SMLM_SLOT_RP2040_ROWS_BYTES)
		return (false);
	walk = smlm_rows_walk(&range);
	while (smlm_rows_next_table(&walk)) {
		say_name("table ", walk.table.project);
		say_name(" ", walk.table.table);
		for (uint32_t i = 0; i < walk.table.column_count; i++)
			say_name(" ", walk.table.columns[i]);
		puts("");
		while (smlm_rows_next_row(&walk, &row)) {
			printf("%" PRIu32 ",%" PRIu64 ",%" PRIu64, row.start,
			    row.ms, row.missing);
			for (uint32_t i = 0; i < walk.table.column_count; i++)
				printf(",%" PRId32, row.numbers[i]);
			puts("");
		}
	}
	printf("passed over %" PRIu32 "\n", smlm_rows_passed_over(&range));
	return (true);
}

int
main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "rows") == 0 ? rows(argv[2]) :
	    argc >= 5 && command(argc, argv))
		return (fflush(stdout) == 0 && !ferror(stdout) ? 0 : 1);
	puts("refused");
	return (1);
}
