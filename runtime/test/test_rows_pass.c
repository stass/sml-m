/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start's pass over the rows' range of a Pico reads.  The log is compiled with
 * its check counted (count_check_add), and the units that it has no cause to read cannot
 * be read at all.
 */

#include <sys/mman.h>

#include <string.h>

#include "rows_bytes.h"
#include "rows_log.h"
#include "run_line.h"
#include "smlm_slot.h"
#include "unit.h"

enum {
	UNITS = SMLM_SLOT_RP2040_ROWS_UNITS,
	PAGES = SMLM_ROWS_UNIT_PAGES,
	CHECKED = SMLM_ROWS_PAGE_BYTES - SMLM_ROWS_CHECKED_FROM,
	HZ = 1000,
	/* A unit that begins a page of every host's memory, of up to 64 KiB. */
	LAST = 160,
};

static const smlm_rows_head_t table = {
	.project = { (const uint8_t *)"logger", 6 },
	.table = { (const uint8_t *)"lamp", 4 },
	.columns = { { (const uint8_t *)"on", 2 } },
	.column_count = 1,
};

static uint32_t bytes_checked, pages_read;

smlm_run_crc_t	count_check_add(smlm_run_crc_t crc, const uint8_t *bytes,
		    size_t length);

smlm_run_crc_t
count_check_add(smlm_run_crc_t crc, const uint8_t *bytes, size_t length)
{
	bytes_checked += (uint32_t)length;
	return (smlm_run_crc_add(crc, bytes, length));
}

static smlm_rows_page_t *
erased_range(void)
{
	smlm_rows_page_t *pages = mmap(NULL, SMLM_SLOT_RP2040_ROWS_BYTES,
	    PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);

	if (pages != MAP_FAILED)
		memset(pages, SMLM_ROWS_FILL_BYTE, SMLM_SLOT_RP2040_ROWS_BYTES);
	return (pages);
}

/*
 * A start over pages: the units up to the last that holds a whole page.  What it reads is
 * counted, and what it runs through the check, its own head with the rest.
 */
static uint32_t
pass_over(const smlm_rows_page_t *pages)
{
	static smlm_rows_log_t log;
	smlm_range_op_t op;

	bytes_checked = 0;
	pages_read = 0;
	smlm_rows_log_begin(&log, &table, UNITS, HZ);
	while (log.state == SMLM_ROWS_READING) {
		op = smlm_rows_log_next(&log, 0);
		pages_read++;
		memcpy(op.to, &pages[op.unit * PAGES + op.slot], sizeof(*pages));
		smlm_rows_log_ended(&log, true);
	}
	return (log.used);
}

/*
 * The range as it is at first: each page is read, and none is run through the check, which
 * takes eight steps a byte.
 */
static void
test_empty_range(smlm_unit_t *unit)
{
	smlm_rows_page_t *pages = erased_range();

	SMLM_CHECK(unit, pages != MAP_FAILED);
	SMLM_CHECK_EQ(unit, sizeof(smlm_rows_page_t) * UNITS * PAGES,
	    SMLM_SLOT_RP2040_ROWS_BYTES);
	SMLM_CHECK_EQ(unit, pass_over(pages), 0);
	SMLM_CHECK_EQ(unit, pages_read, UNITS * PAGES);
	SMLM_CHECK_EQ(unit, bytes_checked, CHECKED);
	munmap(pages, SMLM_SLOT_RP2040_ROWS_BYTES);
}

/* A head and a torn page behind it cost a check each, and no unit before is read. */
static void
test_used_range(smlm_unit_t *unit)
{
	static const char *const names[] = { "logger", "readings", "humidity" };
	smlm_rows_page_t *pages = erased_range();

	SMLM_CHECK(unit, pages != MAP_FAILED);
	rows_bytes_head(&pages[LAST * PAGES], LAST + 1, names, 3);
	rows_bytes_begin(&pages[(LAST + 1) * PAGES], 1, 0, 0);
	pages[(LAST + 1) * PAGES].bytes[100] ^= 1;
	SMLM_CHECK_EQ(unit,
	    mprotect(pages, sizeof(*pages) * LAST * PAGES, PROT_NONE), 0);
	SMLM_CHECK_EQ(unit, pass_over(pages), LAST + 1);
	SMLM_CHECK_EQ(unit, pages_read, (UNITS - LAST) * PAGES);
	SMLM_CHECK_EQ(unit, bytes_checked, 3 * CHECKED);
	SMLM_CHECK_EQ(unit, smlm_rows_units_used(
	    &(smlm_rows_range_t){ .pages = pages, .units = UNITS }), LAST + 1);
	munmap(pages, SMLM_SLOT_RP2040_ROWS_BYTES);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_empty_range),
	SMLM_UNIT_CASE(test_used_range),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv));
}
