/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a command reads of its board's console: one reader, from the report that
 * identifies the program to the end of the command, so that no line which the
 * program says is read by one step and dropped ahead of the next (board_work.h).
 */

#include <string.h>

#include "board_work.h"
#include "serial_board.h"

/* The wait of one read, after which an interrupt is looked for. */
#define	CONSOLE_READ_MS	100

void
board_reader_begin(board_t *b)
{
	smlm_slot_reader_begin(&b->stream.reader);
	board_lines_begin(&b->stream.lines);
	b->stream.identified = false;
}

void
board_stream_begin(board_t *b)
{
	b->stream.at = b->stream.count = 0;
	board_reader_begin(b);
}

/* ---- the console ----------------------------------------------------------- */

bool
board_console_is_open(const board_t *b)
{
	return (b->serial ? b->port != -1 : b->console_open);
}

bool
board_console_open(board_t *b)
{
	board_port_t ignored;

	if (board_console_is_open(b))
		return (true);
	/* A board that its chip's ROM loads has one port for a command. */
	if (board_has_one_port(b))
		return (false);
	if (b->serial)
		(void)serial_board_open(b);
	else
		b->console_open = b->host->open_console(b->host->context,
		    &b->device, &ignored);
	board_stream_begin(b);
	return (board_console_is_open(b));
}

void
board_console_close(board_t *b)
{
	if (b->serial)
		serial_board_close(b);
	else if (b->console_open)
		b->host->close_console(b->host->context);
	b->console_open = false;
}

/* ---- what the program says --------------------------------------------------- */

/*
 * Whether the lines of the reader's report so far say that the texts beside it are of
 * the program that this command put there.
 */
static bool
is_ours(const board_t *b)
{
	const smlm_slot_report_t *const report = &b->stream.reader.report;

#ifndef SMLM_BOARD_SEED_TEXT_BY_DIGEST
	/* Seeded fault: without this, the digest alone names the start. */
	if (b->numbered && (report->number == SMLM_SLOT_NO_NUMBER ||
	    report->number != b->number))
		return (false);
#endif
	return (b->image != NULL && report->slot == SMLM_SLOT_SLOT_STATE_PRESENT &&
	    memcmp(report->digest, b->digest, sizeof(b->digest)) == 0);
}

void
board_tell_running(board_t *b)
{
	if (b->out->told_running)
		return;
	b->out->told_running = true;
	b->host->runs(b->host->context, &b->out->program);
}

/* Hands on what the reader's line says, once it is known whose it is. */
static void
take_said(board_t *b)
{
	board_stream_t *const s = &b->stream;
	const smlm_slot_said_t *const said = &s->reader.said;
	const bool text = said->kind == SMLM_SLOT_LINE_KIND_TEXT;
	const bool in_report = s->reader.last != 0;
	text_news_t news;

#ifndef SMLM_BOARD_SEED_TEXT_OF_ANYONE
	/* Seeded fault: without this, a text of nobody knows whom is shown. */
	if (!s->identified)
		return;
#endif
	news = text_count_take(&b->texts, said->number, text);
	if (!text && !news.again && news.lost == 0)
		return;
	/* A program that says something runs, or did until it stopped. */
	if (in_report && s->reader.report.app == SMLM_SLOT_APP_STATE_RUNNING)
		board_tell_running(b);
	b->host->says(b->host->context, &b->out->program, said, news);
}

/* Whether the report gives the command's program a heap that no load of it gives. */
static bool
has_false_heap(const board_t *b, const smlm_slot_report_t *report)
{
	if (b->image == NULL || report->load != SMLM_SLOT_LINE_KIND_APP ||
	    memcmp(report->digest, b->digest, sizeof(b->digest)) != 0)
		return (false);
#ifdef SMLM_BOARD_SEED_ANY_HEAP
	/* Seeded fault: whatever the board says is shown. */
	return (false);
#else
	return (!shared_heap_can_be(&b->out->program.faults.heap,
	    report->given_heap_bytes));
#endif
}

smlm_slot_reading_t
board_take(board_t *b, uint8_t byte)
{
	smlm_slot_reader_t *const reader = &b->stream.reader;
	const smlm_slot_reading_t reading = smlm_slot_reader_take(reader, byte);

	/* Each report says anew whose the texts are, ahead of those in it. */
	if (reader->last != 0)
		b->stream.identified = is_ours(b);
	if (reading == SMLM_SLOT_READING_SAID)
		take_said(b);
	if (reading != SMLM_SLOT_READING_WHOLE)
		return (reading);
	if (has_false_heap(b, &reader->report))
		return (SMLM_SLOT_READING_BROKEN);
	b->stream.identified = is_ours(b);
	return (reading);
}

/* ---- the next report ---------------------------------------------------------- */

bool
board_is_over(const board_t *b)
{
	return (b->host->interrupted(b->host->context) ||
	    (b->stays && !b->host->is_read(b->host->context)));
}

static int
read_console(board_t *b)
{
	board_stream_t *const s = &b->stream;

	return (b->serial ? b->host->read_port(b->host->context, b->port,
	    s->bytes, sizeof(s->bytes), CONSOLE_READ_MS) :
	    b->host->read_console(b->host->context, s->bytes, sizeof(s->bytes),
	    CONSOLE_READ_MS));
}

board_heard_t
board_listen(board_t *b, int64_t until)
{
	board_stream_t *const s = &b->stream;
	board_said_t line;
	uint8_t byte;
	int count;

	for (;;) {
		while (s->at < s->count) {
			byte = s->bytes[s->at++];
			if (b->serial && board_lines_take(&s->lines, byte,
			    &line) && (line.by_watchdog || line.by_button))
				return (BOARD_HEARD_LOADER);
			switch (board_take(b, byte)) {
			case SMLM_SLOT_READING_MORE:
			case SMLM_SLOT_READING_BROKEN:
			case SMLM_SLOT_READING_SAID:
				break;
			case SMLM_SLOT_READING_OTHER_FORMAT:
				b->out->identity = s->reader.report.identity;
				return (BOARD_HEARD_OTHER_FORMAT);
			case SMLM_SLOT_READING_WHOLE:
				return (BOARD_HEARD_REPORT);
			}
		}
		if (board_is_over(b))
			return (BOARD_HEARD_END);
		if (board_now(b) >= until)
			return (BOARD_HEARD_NOTHING);
		count = read_console(b);
		if (count == BOARD_CONSOLE_LOST) {
			board_console_close(b);
			return (BOARD_HEARD_LOSS);
		}
		s->at = 0;
		s->count = (size_t)count;
	}
}
