/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "rows_log.h"

#include <stddef.h>

#include "smlmicro.h"
#include "ticks.h"

/* The milliseconds that ticks are, rounded down.  None of the products passes 64 bits. */
static uint64_t
ms_of_ticks(uint64_t ticks, uint32_t hz)
{
	return (ticks / hz * 1000 + ticks % hz * 1000 / hz);
}

/* ---- the two pages ---- */

/* No row waits: the next one is the first of a page. */
static void
empty_open(smlm_rows_log_t *log)
{
	log->holds.count = 0;
	__builtin_memset(&log->open, SMLM_ROWS_FILL_BYTE, sizeof(log->open));
}

static uint8_t *
put_name(uint8_t *to, const smlm_rows_name_t *name)
{
	*to++ = (uint8_t)name->length;
	__builtin_memcpy(to, name->text, name->length);
	return (to + name->length);
}

/* The head of each unit of the start that has this number. */
static void
make_head(smlm_rows_log_t *log, uint32_t number)
{
	const smlm_rows_head_t *table = log->table;
	uint8_t *at = &log->head.bytes[SMLM_ROWS_HEAD_SIZE];

	__builtin_memset(&log->head, SMLM_ROWS_FILL_BYTE, sizeof(log->head));
	smlm_rows_put_head(log->head.bytes, &(smlm_rows_head_fields_t){
		.layout = SMLM_ROWS_PAGE_LAYOUT_HEAD,
		.columns = (uint8_t)table->column_count,
		.number = (uint16_t)number,
	});
	at = put_name(at, &table->project);
	at = put_name(at, &table->table);
	for (uint32_t i = 0; i < table->column_count; i++)
		at = put_name(at, &table->columns[i]);
	smlm_kept_page_seal(&log->head);
}

/* ---- a start ---- */

void
smlm_rows_log_begin(smlm_rows_log_t *log, const smlm_rows_head_t *table,
    uint32_t units, uint32_t hz)
{
	smlm_rows_full_page_info_t full = { .rows = 0 };

	smlm_rows_full_page_lookup((uint8_t)table->column_count, &full);

	/* Member by member: a whole log made first would take its size of stack. */
	log->holds = (smlm_rows_rows_fields_t){
		.layout = SMLM_ROWS_PAGE_LAYOUT_ROWS,
		.columns = (uint8_t)table->column_count,
	};
	empty_open(log);
	log->table = table;
	log->oldest = 0;
	log->wait = smlm_ticks((uint64_t)SMLM_ROWS_WAIT_MS * 1000, hz);
	log->hz = hz;
	log->room = (uint32_t)full.rows;
	log->added = 0;
	log->units = units;
	log->unread = units * SMLM_ROWS_PAGES;
	log->used = 0;
	log->left = 0;
	log->state = SMLM_ROWS_READING;
	log->out = SMLM_RANGE_NOTHING;
}

/* The start's read is over: it writes behind the first used units. */
static void
stand_behind(smlm_rows_log_t *log, uint32_t used)
{
	uint32_t number;

#ifdef SMLM_ROWS_SEED_FULL_UNIT_ERASED
	/* Seeded fault: a start erases the last unit that holds a page. */
	if (used > 0)
		used--;
#endif
	log->used = used;
#ifdef SMLM_ROWS_SEED_FOUND_UNIT_CONTINUED
	/* Seeded fault: a start goes on behind the last whole page that it found. */
	log->left = used * SMLM_ROWS_PAGES - log->unread;
#endif
	if (log->left == 0 && used == log->units) {
		log->state = SMLM_ROWS_FULL;
		return;
	}
#if defined(SMLM_ROWS_SEED_NUMBER_OF_THE_UNIT_BEFORE)
	/* Seeded fault: a start has the number of the unit before its first. */
	number = used > 0 ? used : 1;
#elif defined(SMLM_ROWS_SEED_NUMBER_ALTERNATES)
	/* Seeded fault: a start's number is only another than that of the start before. */
	number = used % 2 + 1;
#else
	number = used + 1;
#endif
	make_head(log, number);
	log->state = SMLM_ROWS_WRITING;
}

/* The last page of the unread ones was read, and lies in head. */
static void
read_ended(smlm_rows_log_t *log, bool succeeded)
{
	const uint32_t page = log->unread - 1;
	bool is_whole;

#ifndef SMLM_ROWS_SEED_UNREAD_IS_EMPTY
	if (!succeeded) {
		log->state = SMLM_ROWS_FAILED;
		return;
	}
#else
	/* Seeded fault: a page that could not be read is one that is not whole. */
#endif
	is_whole = succeeded && smlm_kept_page_is_whole(&log->head);
#ifdef SMLM_ROWS_SEED_HEADS_ALONE
	/* Seeded fault: a unit whose head is not whole counts as one without a page. */
	is_whole = is_whole && page % SMLM_ROWS_PAGES == 0;
#endif
	if (is_whole) {
		stand_behind(log, page / SMLM_ROWS_PAGES + 1);
		return;
	}
	log->unread = page;
	if (page == 0)
		stand_behind(log, 0);
}

/* ---- the operations ---- */

static void
erase_ended(smlm_rows_log_t *log, bool succeeded)
{
#ifdef SMLM_ROWS_SEED_REFUSED_ERASE_TAKEN
	/* Seeded fault: a refused erase is taken as done. */
	succeeded = true;
#endif
	if (!succeeded) {
		log->state = SMLM_ROWS_FAILED;
		return;
	}
	log->used++;
	log->left = SMLM_ROWS_PAGES;
#ifdef SMLM_ROWS_SEED_NUMBER_OF_EACH_UNIT
	/* Seeded fault: each unit of a start is numbered by its own place. */
	make_head(log, log->used);
#endif
}

/* Whether the page that the log writes next, or is writing, is its unit's head. */
static bool
is_at_head(const smlm_rows_log_t *log)
{
	return (log->left == SMLM_ROWS_PAGES);
}

static void
write_ended(smlm_rows_log_t *log, bool succeeded)
{
	const bool had_rows = !is_at_head(log);

	if (!succeeded) {
		log->state = SMLM_ROWS_FAILED;
		return;
	}
#ifdef SMLM_ROWS_SEED_PAGE_REWRITTEN
	/* Seeded fault: a page with room is written again with the rows to come. */
	if (had_rows && log->holds.count < log->room)
		return;
#endif
	log->left--;
#ifdef SMLM_ROWS_SEED_ROWS_CARRIED
	/* Seeded fault: the next page has the rows of one with room too. */
	if (had_rows && log->holds.count < log->room)
		return;
#endif
	if (had_rows)
		empty_open(log);
	if (log->left == 0 && log->used == log->units)
		log->state = SMLM_ROWS_FULL;
}

void
smlm_rows_log_ended(smlm_rows_log_t *log, bool succeeded)
{
	const smlm_range_work_t ended = log->out;

	log->out = SMLM_RANGE_NOTHING;
	switch (ended) {
	case SMLM_RANGE_NOTHING:
		break;
	case SMLM_RANGE_READ:
		read_ended(log, succeeded);
		break;
	case SMLM_RANGE_ERASE:
		erase_ended(log, succeeded);
		break;
	case SMLM_RANGE_WRITE:
		write_ended(log, succeeded);
		break;
	}
}

/* What a page that is due needs next: its unit's erase, the unit's head, or its own write. */
static smlm_range_op_t
write_due(smlm_rows_log_t *log)
{
	const smlm_rows_page_t *page = &log->head;

	if (log->left == 0)
		return ((smlm_range_op_t){
			.work = SMLM_RANGE_ERASE,
			.unit = log->used,
		});
	if (!is_at_head(log)) {
		smlm_rows_put_rows(log->open.bytes, &log->holds);
		smlm_kept_page_seal(&log->open);
		page = &log->open;
	}
	return ((smlm_range_op_t){
		.work = SMLM_RANGE_WRITE,
		.unit = log->used - 1,
		.slot = SMLM_ROWS_PAGES - log->left,
		.from = page->bytes,
	});
}

/* When the open page is due. */
static uint64_t
due_at(const smlm_rows_log_t *log)
{
	if (log->holds.count == 0)
		return (SMLM_NEVER);
	if (log->holds.count == log->room)
		return (0);
#ifndef SMLM_ROWS_SEED_NO_SMALL_PAGE
	if (log->holds.count > log->holds.before)
		return (0);
#else
	/* Seeded fault: a start's first pages wait for as many rows as any other. */
#endif
	return (smlm_instant(log->oldest, log->wait));
}

uint64_t
smlm_rows_log_wake(const smlm_rows_log_t *log)
{
	if (log->out != SMLM_RANGE_NOTHING)
		return (SMLM_NEVER);
	switch (log->state) {
	case SMLM_ROWS_READING:
		return (0);
	case SMLM_ROWS_WRITING:
		return (due_at(log));
	case SMLM_ROWS_FULL:
	case SMLM_ROWS_FAILED:
		break;
	}
	return (SMLM_NEVER);
}

smlm_range_op_t
smlm_rows_log_next(smlm_rows_log_t *log, uint64_t now)
{
	smlm_range_op_t op = { .work = SMLM_RANGE_NOTHING };

	if (now < smlm_rows_log_wake(log))
		return (op);

	if (log->state == SMLM_ROWS_READING)
		op = (smlm_range_op_t){
			.work = SMLM_RANGE_READ,
			.unit = (log->unread - 1) / SMLM_ROWS_PAGES,
			.slot = (log->unread - 1) % SMLM_ROWS_PAGES,
			.to = log->head.bytes,
		};
	else
		op = write_due(log);
	log->out = op.work;
	return (op);
}

/* ---- a row ---- */

/* Whether the open page takes another row: it has room, and its own write is not out. */
static bool
has_room(const smlm_rows_log_t *log)
{
	return (log->holds.count < log->room &&
	    (log->out != SMLM_RANGE_WRITE || is_at_head(log)));
}

/* Puts a row behind those of the open page, which has room for it. */
static void
put_row(smlm_rows_log_t *log, const int32_t *numbers, uint64_t ms)
{
	const uint32_t columns = log->holds.columns;
	uint8_t *at = &log->open.bytes[SMLM_ROWS_ROWS_SIZE +
	    log->holds.count * smlm_rows_row_bytes(columns)];

	/* A page waits for minutes, and the field holds weeks. */
	smlm_rows_put_row(at, &(smlm_rows_row_fields_t){
		.later = (uint32_t)(ms - log->holds.time),
	});
	at += SMLM_ROWS_ROW_SIZE;
	for (uint32_t i = 0; i < columns; i++, at += SMLM_ROWS_NUMBER_BYTES)
		smlm_rows_put_le(at, (uint32_t)numbers[i], SMLM_ROWS_NUMBER_BYTES);
	log->holds.count++;
}

smlm_rows_add_t
smlm_rows_log_add(smlm_rows_log_t *log, const int32_t *numbers, uint64_t now)
{
	const uint32_t before = log->added;
	const uint64_t ms = ms_of_ticks(now, log->hz);

	if (log->state == SMLM_ROWS_FULL)
		return (SMLM_ROWS_ADD_FULL);
	if (log->state == SMLM_ROWS_FAILED)
		return (SMLM_ROWS_ADD_FAILED);

	log->added++;
	if (!has_room(log))
		return (SMLM_ROWS_ADD_WAITING);
	if (log->holds.count == 0) {
		log->holds.before = before;
		log->holds.time = ms;
		log->oldest = now;
	}
#ifdef SMLM_ROWS_SEED_DEADLINE_ANEW
	/* Seeded fault: each row puts the page's deadline off. */
	log->oldest = now;
#endif
	put_row(log, numbers, ms);
	return (SMLM_ROWS_ADD_TAKEN);
}
