/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The reader of the log of rows that a board keeps without power.
 *
 * The log's range is units of SMLM_ROWS_PAGES pages, where the board erases a unit
 * and writes a page.  A unit's first page is its head, which states a start's number, the
 * names of a project and a table, and the columns; the others hold rows.  Each unit is
 * judged by itself: a page of rows is read under the head of its own unit, if each of its
 * rows has a number for each of the head's columns, and every other page is passed over.
 *
 * A start of the board writes one unit behind another, all with one number, which is the
 * place of its first unit counted from 1.  So a unit goes on with the start of the unit
 * before it if both have a head, the two state one number, and that is not the unit's own
 * place: there a start begins, whatever stands before it.
 *
 * The bytes are untrusted: whatever they are, each function reads within the range and
 * ends after a number of steps that the count of units bounds.  They stay as they are for
 * as long as what was read of them is used.
 *
 * Freestanding, with no static state and no effect but on what it is handed.
 */

#ifndef SMLM_ROWS_H
#define	SMLM_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "kept_page.h"
#include "smlm_rows.h"

/* A test that runs every order of events takes units of few pages. */
enum {
#ifndef SMLM_TEST_RANGE_SLOTS
	SMLM_ROWS_PAGES = SMLM_ROWS_UNIT_PAGES,	/* of a unit */
#else
	SMLM_ROWS_PAGES = SMLM_TEST_RANGE_SLOTS,
#endif
};

typedef smlm_kept_page_t smlm_rows_page_t;

/* The units behind one another from pages on, where they lie: in flash or in a copy. */
typedef struct smlm_rows_range {
	const smlm_rows_page_t	*pages;
	uint32_t		 units;
} smlm_rows_range_t;

/* A name of a head, in the page: letters, digits and '_' behind a letter. */
typedef struct smlm_rows_name {
	const uint8_t	*text;
	uint32_t	 length;
} smlm_rows_name_t;

typedef struct smlm_rows_head {
	smlm_rows_name_t	project;
	smlm_rows_name_t	table;
	smlm_rows_name_t	columns[SMLM_ROWS_COLUMNS_MOST];
	uint32_t		column_count;
	uint32_t		number;		/* of the start */
} smlm_rows_head_t;

typedef struct smlm_rows_row {
	uint64_t	ms;		/* from the start to the adding of the row */
	/*
	 * The rows that the start says it added before this one and that the walk handed
	 * out neither under this start nor told of before.  Behind a missing head they
	 * count what the walk handed out as another start's, too.
	 */
	uint64_t	missing;
	uint32_t	start;		/* of the table's that left rows, counted from 1 */
	int32_t		numbers[SMLM_ROWS_COLUMNS_MOST];	/* one for each column */
} smlm_rows_row_t;

/* The bytes of a row of columns numbers in a page. */
static inline uint32_t
smlm_rows_row_bytes(uint32_t columns)
{
	return (SMLM_ROWS_ROW_SIZE + columns * SMLM_ROWS_NUMBER_BYTES);
}

/*
 * Whether page is a head: it is whole, states the layout of one, and keeps the bounds and
 * the grammar of each name.  Fills *head if so, and leaves it alone if not.
 */
bool	smlm_rows_read_head(const smlm_rows_page_t *page, smlm_rows_head_t *head);

/*
 * Whether page is a page of rows, of any number of columns: it is whole, states the layout
 * of one, and keeps the bounds of one.  Fills *states if so, and leaves it alone if not.
 */
bool	smlm_rows_read_rows(const smlm_rows_page_t *page,
	    smlm_rows_rows_fields_t *states);

/*
 * The units up to the last one that holds a whole page, 0 without one.  A start writes
 * behind them (rows_log.h), and finds the range full if there is no unit more.
 */
uint32_t	smlm_rows_units_used(const smlm_rows_range_t *range);

/* The pages that are neither erased, nor a unit's head, nor rows that are read. */
uint32_t	smlm_rows_passed_over(const smlm_rows_range_t *range);

/*
 * A walk over the rows of a range: one table after another, in the order in which the range
 * first names them, and of each its rows in the order of the range.  Heads that state the
 * same project, table and columns are of one table.
 *
 * A caller reads table, the head of the table's first unit.  The other members are the
 * walk's alone.
 */
typedef struct smlm_rows_walk {
	smlm_rows_head_t	table;
	smlm_rows_range_t	range;
	uint32_t		next_table_unit;	/* where the next table is looked for */

	/* The page that is looked at next, and the unit that it lies in. */
	uint32_t		next_page;	/* of the range */
	smlm_rows_head_t	head;
	bool			has_head;
	bool			is_of_table;
	uint32_t		start_unit;	/* in which this unit's start began */

	/* The page whose rows are handed out. */
	smlm_rows_rows_fields_t	states;
	const uint8_t		*next_row;
	uint32_t		rows_left;	/* 0 before the table's first page */

	/* The start whose rows are handed out. */
	uint32_t		start;		/* 0 before the table's first */
	uint32_t		row_start_unit;	/* its start_unit */
	uint64_t		rows_added;	/* by it, up to the end of the page */
	uint64_t		missing;	/* before the next row */
} smlm_rows_walk_t;

/* A walk that stands before the first table. */
smlm_rows_walk_t	smlm_rows_walk(const smlm_rows_range_t *range);

/*
 * Goes to the next table; false if there is none, and then walk is over.  It may have no
 * row: a start that is cut behind a head leaves that.
 */
bool	smlm_rows_next_table(smlm_rows_walk_t *walk);

/* Fills *row with the table's next row; false, and *row as it was, if there is none. */
bool	smlm_rows_next_row(smlm_rows_walk_t *walk, smlm_rows_row_t *row);

#endif /* !SMLM_ROWS_H */
