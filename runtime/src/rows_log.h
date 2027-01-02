/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The writer of the log of rows on a range of flash: the rows that wait, and the order of
 * the operations by which they get there.  It performs none: it names the next one and is
 * told how it ended (range_op.h), where a slot is a page.
 *
 * A start reads the range from its end up to the first page that is whole.  It writes only
 * behind that page's unit: when its first page of rows is due it erases the next unit,
 * writes the unit's head and then the page; later pages fill the unit, and the next due
 * one takes the next unit.  Every head of a start states one number, the place of its first
 * unit counted from 1.  So a page is written once, into a unit that this start erased, and
 * no erase falls on a unit in which a whole page was found.
 *
 * Rows wait in the open page, in RAM.  It is due when it is full, when it holds more rows
 * than the start added before it, which makes a start's first pages small, and when its
 * oldest row has waited SMLM_ROWS_WAIT_MS.  Rows join it until its write begins.
 *
 * Behind the last unit the range is full, and an operation that does not succeed, a read
 * of the start's too, ends the writing until the next start.  Nothing here clears a range.
 *
 * Freestanding, with no static state; all of it is in smlm_rows_log_t.
 */

#ifndef SMLM_ROWS_LOG_H
#define	SMLM_ROWS_LOG_H

#include <stdint.h>

#include "range_op.h"
#include "rows.h"

typedef enum smlm_rows_state {
	SMLM_ROWS_READING,	/* the start's read of the range is not over */
	SMLM_ROWS_WRITING,	/* each page is written once it is due */
	SMLM_ROWS_FULL,		/* no page is left, and only a clear gives one */
	SMLM_ROWS_FAILED,	/* no page is written any more in this start */
} smlm_rows_state_t;

/* What has become of a row that is added. */
typedef enum smlm_rows_add {
	SMLM_ROWS_ADD_TAKEN,	/* it waits in the open page */
	/*
	 * It is dropped: the open page has no room until its own write has ended.  The count
	 * of rows that the next page states shows it, if there is a next page.
	 */
	SMLM_ROWS_ADD_WAITING,
	SMLM_ROWS_ADD_FULL,	/* it is dropped: the state is SMLM_ROWS_FULL */
	SMLM_ROWS_ADD_FAILED,	/* it is dropped: the state is SMLM_ROWS_FAILED */
} smlm_rows_add_t;

/*
 * Its members are this module's alone; a caller reads state.
 *
 * Once the start has read the range, the writer stands in the last of the first used units,
 * of which this start has erased the last left pages and not written them.
 */
typedef struct smlm_rows_log {
	smlm_rows_page_t	 open;	/* the rows that wait, each in its place */
	smlm_rows_page_t	 head;	/* a page that is read, and later each unit's head */
	smlm_rows_rows_fields_t	 holds;	/* what open will state of its rows */
	const smlm_rows_head_t	*table;
	uint64_t		 oldest;	/* when the first row of open was added */
	uint64_t		 wait;		/* the longest that it waits, in ticks */
	uint32_t		 hz;
	uint32_t		 room;		/* the rows of a full page */
	/*
	 * In this start, dropped rows too.  Rows are dropped only while a page waits for an
	 * operation, so a range is full long before this count is.
	 */
	uint32_t		 added;
	uint32_t		 units;		/* of the range */
	uint32_t		 unread;	/* the first pages of the range */
	uint32_t		 used;		/* see above */
	uint32_t		 left;
	smlm_rows_state_t	 state;
	smlm_range_work_t	 out;		/* the operation that has not ended */
} smlm_rows_log_t;

/*
 * A start with a range of units units, from 1 to 65,535, and a table whose names and columns
 * keep the bounds of a head (smlm_rows_read_head).  The log uses the table, but not its
 * number, until the next start.  The engine's clock has hz ticks a second, at least 1,000,
 * and begins with the start.
 */
void	smlm_rows_log_begin(smlm_rows_log_t *log, const smlm_rows_head_t *table,
	    uint32_t units, uint32_t hz);

/*
 * The next operation, which is then out; SMLM_RANGE_NOTHING while one is, or when nothing
 * is to be done yet.
 */
smlm_range_op_t	smlm_rows_log_next(smlm_rows_log_t *log, uint64_t now);

/*
 * The instant for which smlm_rows_log_next waits, if no row comes until then, which may be
 * past: 0 for a start's read and for a page that holds enough rows, SMLM_NEVER while an
 * operation is out or no row waits.
 */
uint64_t	smlm_rows_log_wake(const smlm_rows_log_t *log);

/* The operation that is out has ended. */
void	smlm_rows_log_ended(smlm_rows_log_t *log, bool succeeded);

/*
 * Adds a row of a number for each column of the table, at any time behind the start, also
 * while an operation is out.  A row that was taken is lost only if its page is not written:
 * the power goes, state becomes SMLM_ROWS_FAILED, or the start's read finds the range full.
 */
smlm_rows_add_t	smlm_rows_log_add(smlm_rows_log_t *log, const int32_t *numbers,
		    uint64_t now);

#endif /* !SMLM_ROWS_LOG_H */
