/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The lines of what a program says, as the ready-made firmware makes them and smlm
 * reads them: the spelling of every byte and where a line cuts a text, against the
 * specification's vectors; and that nothing a board says is, sent back to it, the
 * request for its loader.  The writer is compiled here, for the lines of items that this
 * test makes.
 */

#include <stdio.h>
#include <string.h>

#include "run_line.h"

/* The bytes of a text that the writer reads, and of a line that it checks. */
static uint32_t smlm_ready_text_reads, checked_bytes;

static smlm_run_crc_t
counted_crc_add(smlm_run_crc_t crc, const uint8_t *bytes, size_t count)
{
	checked_bytes += (uint32_t)count;
	return (smlm_run_crc_add(crc, bytes, count));
}

#define	SMLM_READYMADE_COUNTED
#define	smlm_run_crc_add	counted_crc_add
#include "report.c"
#undef smlm_run_crc_add
#include "loader_line.h"
#include "restart.h"
#include "slot_report.h"
#include "smlm_loader_vectors.h"
#include "smlm_text_vectors.h"
#include "unit.h"

#define	COUNT(a)	(sizeof(a) / sizeof((a)[0]))
#define	SPEAKER		0x1234
#define	NUMBER		UINT64_C(0x123456789abcdef0)

/* ---- the lines ------------------------------------------------------------ */

/* The line of a record of count bytes, first of them in one piece. */
static void
line_of(smlm_ready_report_t *r, const uint8_t *bytes, uint32_t count,
    uint32_t first, bool cut)
{
	const smlm_text_item_t item = { .kind = SMLM_TEXT_RECORD,
	    .process = SPEAKER, .number = NUMBER, .first = bytes,
	    .first_bytes = first, .second = bytes + first,
	    .second_bytes = count - first, .cut = cut };

	*r = (smlm_ready_report_t){ 0 };
	said_line(r, &item, item.number, item.number + 1);
	put(r, '\n');
}

/* What the reader makes of the line behind a newline. */
static smlm_slot_reading_t
read_line(smlm_slot_reader_t *reader, const smlm_ready_report_t *r)
{
	smlm_slot_reading_t reading;

	smlm_slot_reader_begin(reader);
	reading = smlm_slot_reader_take(reader, '\n');
	for (uint32_t i = 0; i < r->length; i++) {
		if (reading != SMLM_SLOT_READING_MORE)
			return (SMLM_SLOT_READING_BROKEN);
		reading = smlm_slot_reader_take(reader, (uint8_t)r->line[i]);
	}
	return (reading);
}

/* Every byte has the specification's spelling, and is read back from it. */
static void
test_spellings(smlm_unit_t *unit)
{
	static smlm_slot_reader_t reader;
	smlm_ready_report_t r;

	for (uint32_t byte = 0; byte < 256; byte++) {
		const uint8_t text = (uint8_t)byte;
		char want[64];

		line_of(&r, &text, 1, 1, false);
		(void)snprintf(want, sizeof(want),
		    " 123456789abcdef0 00001234 =%s\n", smlm_text_spellings[byte]);
		r.line[r.length] = '\0';
		SMLM_CHECK(unit, strncmp(r.line, "text ", 5) == 0 &&
		    strcmp(r.line + 13, want) == 0);
		SMLM_CHECK_EQ(unit, read_line(&reader, &r), SMLM_SLOT_READING_SAID);
		SMLM_CHECK(unit, reader.said.kind == SMLM_SLOT_LINE_KIND_TEXT &&
		    reader.said.number == NUMBER && reader.said.slot == SPEAKER &&
		    !reader.said.cut && reader.said.text.count == 1 &&
		    reader.said.text.untrusted[0] == byte);
	}
}

/* A line cuts a text where the specification does, however the queue has it. */
static void
test_cuts(smlm_unit_t *unit)
{
	static smlm_slot_reader_t reader;
	smlm_ready_report_t r;

	for (size_t i = 0; i < COUNT(smlm_text_vectors); i++) {
		const smlm_text_vector_t *v = &smlm_text_vectors[i];
		const uint8_t *bytes = (const uint8_t *)v->bytes;

		for (uint32_t first = 0; first <= v->record; first++) {
			line_of(&r, bytes, v->record, first, v->record < v->count);
			SMLM_CHECK_EQ(unit, read_line(&reader, &r),
			    SMLM_SLOT_READING_SAID);
			SMLM_CHECK(unit, reader.said.text.count == v->line);
			SMLM_CHECK(unit, memcmp(reader.said.text.untrusted, bytes,
			    v->line) == 0);
			SMLM_CHECK_EQ(unit, reader.said.cut, v->cut);
		}
	}
}

/*
 * The writer goes over a text once, but for the few bytes in which it looks for a
 * character's start, and over the line once more, for its check.
 */
static void
test_costs(smlm_unit_t *unit)
{
	uint8_t text[SMLM_TEXT_SHOWN_BYTES];
	smlm_ready_report_t r;

	for (uint32_t kind = 0; kind <= 1; kind++) {
		memset(text, kind == 0 ? 'a' : 0x80, sizeof(text));
		smlm_ready_text_reads = checked_bytes = 0;
		line_of(&r, text, sizeof(text), sizeof(text) / 2, false);
		SMLM_CHECK(unit, smlm_ready_text_reads <=
		    sizeof(text) + (kind == 0 ? 0 : 6));
		SMLM_CHECK(unit, checked_bytes <= r.length);
	}
}

/* ---- the reader ----------------------------------------------------------- */

/* The line with its check behind its tag, and newlines around it. */
static size_t
checked(char *out, size_t room, const char *tag, const char *rest)
{
	char bare[256];
	const int count = snprintf(bare, sizeof(bare), "%s %s", tag, rest);
	const uint32_t check = smlm_run_crc_end(smlm_run_crc_add(
	    smlm_run_crc_begin(), (const uint8_t *)bare, (size_t)count));

	return ((size_t)snprintf(out, room, "\n%s %08x %s\n", tag, check, rest));
}

/* How many lines of what a program says the reader takes from the bytes. */
static uint32_t
said_in(smlm_slot_reader_t *reader, const char *bytes, size_t count)
{
	uint32_t said = 0;

	smlm_slot_reader_begin(reader);
	for (size_t i = 0; i < count; i++)
		if (smlm_slot_reader_take(reader, (uint8_t)bytes[i]) ==
		    SMLM_SLOT_READING_SAID)
			said++;
	return (said);
}

#define	NUMBERED	"0000000000000007 00000000 "

/* A line that the encoder does not make is none, though its check is right. */
static void
test_misspelled(smlm_unit_t *unit)
{
	static const char *const texts[] = { "", "!", "a", "=\\", "=\\x", "=\\x0",
	    "=\\x1B", "=\\x1g", "=\\x41", "=\\x0a", "=\\x5c", "=\\t", "=a\\",
	    "=a\tb", "=\x7f", "=\xc2\xb0" };
	static smlm_slot_reader_t reader;
	char line[256], text[128];

	for (size_t i = 0; i < COUNT(texts); i++) {
		(void)snprintf(text, sizeof(text), NUMBERED "%s", texts[i]);
		SMLM_CHECK_EQ(unit, said_in(&reader, line, checked(line,
		    sizeof(line), "text", text)), 0);
	}
	SMLM_CHECK_EQ(unit, said_in(&reader, line, checked(line, sizeof(line),
	    "text", NUMBERED "=\\x1b \\\\ \\n")), 1);
	SMLM_CHECK(unit, reader.said.text.count == 5 &&
	    memcmp(reader.said.text.untrusted, "\x1b \\ \n", 5) == 0);
	SMLM_CHECK_EQ(unit, said_in(&reader, line, checked(line, sizeof(line),
	    "text", "000000000000007 00000000 =")), 0);
	SMLM_CHECK_EQ(unit, said_in(&reader, line, checked(line, sizeof(line),
	    "count", "0000000000000007 0")), 0);
	SMLM_CHECK_EQ(unit, said_in(&reader, line, checked(line, sizeof(line),
	    "count", "ffffffffffffffff")), 1);
	SMLM_CHECK(unit, reader.said.kind == SMLM_SLOT_LINE_KIND_BARE_COUNT &&
	    reader.said.number == UINT64_MAX && reader.said.text.count == 0);
}

/* A changed byte, whichever it is, leaves no record: the check does not hold. */
static void
test_changed(smlm_unit_t *unit)
{
	static smlm_slot_reader_t reader;
	char line[256];
	const size_t count = checked(line, sizeof(line), "text",
	    NUMBERED "=some words");

	for (size_t at = 1; at + 1 < count; at++)
		for (uint32_t change = 1; change < 256; change++) {
			line[at] = (char)((uint8_t)line[at] ^ change);
			SMLM_CHECK_EQ(unit, said_in(&reader, line, count), 0);
			line[at] = (char)((uint8_t)line[at] ^ change);
		}
	SMLM_CHECK_EQ(unit, said_in(&reader, line, count), 1);
}

/*
 * A reader that begins in the middle of a text line takes nothing of its rest, whatever a
 * program made it spell: a report, or another record.
 */
static void
test_begins_in_a_text(smlm_unit_t *unit)
{
	static const char report[] = SMLM_SLOT_IDENTITY_START " 0.1 A board";
	static smlm_slot_reader_t reader;
	char record[256];
	const size_t count = checked(record, sizeof(record), "text",
	    NUMBERED "=false");
	const struct {
		const char	*rest;
		size_t		 count;
	} rests[] = { { report, sizeof(report) - 1 }, { record + 1, count - 2 } };

	for (size_t i = 0; i < COUNT(rests); i++) {
		smlm_slot_reader_begin(&reader);
		for (size_t k = 0; k < rests[i].count; k++)
			(void)smlm_slot_reader_take(&reader,
			    (uint8_t)rests[i].rest[k]);
		SMLM_CHECK_EQ(unit, smlm_slot_reader_take(&reader, '\n'),
		    SMLM_SLOT_READING_MORE);
		SMLM_CHECK(unit, reader.last == 0);
	}
}

/* ---- the echo ------------------------------------------------------------- */

static bool obeyed;

static void
reset(void *context)
{
	(void)context;
	obeyed = true;
}

/* Whether the running firmware obeys the count bytes, its own ones sent back. */
static bool
obeys(const char *bytes, size_t count)
{
	static uint8_t mark[SMLM_SLOT_MARK_SIZE];
	const smlm_restart_t restart = { .mark = mark, .reset = reset };
	smlm_request_reader_t reader;

	obeyed = false;
	smlm_request_reader_begin(&reader, &restart, SMLM_SLOT_NO_NUMBER);
	smlm_request_reader_take(&reader, (const uint8_t *)bytes, count);
	return (obeyed);
}

/*
 * Whether any echo of the line is obeyed: from every byte of it on, with every run of the
 * bytes behind left out.
 */
static bool
any_echo_obeyed(const char *line, size_t count)
{
	char echo[2 * SMLM_SLOT_ANSWER_LINE_BYTES];

	for (size_t from = 0; from < count; from++)
		for (size_t at = from; at < count; at++)
			for (size_t end = at; end < count; end++) {
				memcpy(echo, line + from, at - from);
				memcpy(echo + at - from, line + end, count - end);
				if (obeys(echo, at - from + count - end))
					return (true);
				if (at == from)
					break;
			}
	return (false);
}

/* The request of a command, and the same line without the byte ahead of it. */
static size_t
request_text(char *out, bool with_byte)
{
	const smlm_loader_line_t line = { .kind = SMLM_SLOT_LOADER_LINE_REQUEST,
	    .number = 9 };

	if (!with_byte)
		return (checked(out, SMLM_SLOT_ANSWER_LINE_BYTES, "load",
		    "00000009"));
	return (smlm_loader_line_write(&line, (uint8_t *)out,
	    SMLM_SLOT_ANSWER_LINE_BYTES));
}

/*
 * Nothing that a board says is a request when a terminal sends it back, whatever is lost
 * of it: not a program's text that spells one, and no other line of the console.
 */
static void
test_echo(smlm_unit_t *unit)
{
	const smlm_ready_start_t start = { .slot = SMLM_SLOT_SLOT_STATE_NONE };
	const smlm_config_t config = { 0 };
	char request[SMLM_SLOT_ANSWER_LINE_BYTES];
	const char *line;
	int lines = 0;
	uint8_t all[256];
	smlm_ready_report_t r;
	size_t count;

	count = request_text(request, true);
	SMLM_CHECK(unit, count + 1 == SMLM_SLOT_REQUEST_LINE_BYTES);
	SMLM_CHECK(unit, obeys(request, count));
	line_of(&r, (const uint8_t *)request, (uint32_t)count, 0, false);
	SMLM_CHECK(unit, !any_echo_obeyed(r.line, r.length));
	/* Without its last newline, which would be escaped. */
	line_of(&r, (const uint8_t *)request, (uint32_t)count - 1, 0, false);
	SMLM_CHECK(unit, !any_echo_obeyed(r.line, r.length));
	count = request_text(request, false);
	SMLM_CHECK(unit, !obeys(request, count));
	line_of(&r, (const uint8_t *)request + 1, (uint32_t)count - 2, 0, false);
	SMLM_CHECK(unit, !any_echo_obeyed(r.line, r.length));

	/* The byte is in no line that the board writes. */
	for (size_t i = 0; i < sizeof(all); i++)
		all[i] = (uint8_t)i;
	for (uint32_t from = 0; from < sizeof(all); from++) {
		line_of(&r, all + from, (uint32_t)sizeof(all) - from, 0, false);
		SMLM_CHECK(unit, memchr(r.line, SMLM_SLOT_REQUEST_BYTE,
		    r.length) == NULL && memchr(r.line, '\n', r.length) ==
		    r.line + r.length - 1);
	}
	for (size_t i = 0; i < COUNT(smlm_loader_samples); i++) {
		const char *text = smlm_loader_samples[i].text;

		if (smlm_loader_samples[i].side == SMLM_SLOT_SIDE_TO_HOST)
			SMLM_CHECK(unit, !any_echo_obeyed(text, strlen(text)));
	}
	smlm_ready_report_begin(&r, "smlmicro 00000002 0.1 A board\n", &config, 1,
	    &start, NULL, SMLM_OK);
	while ((line = smlm_ready_report_next(&r, 0, 1, &count)) != NULL) {
		SMLM_CHECK(unit, !any_echo_obeyed(line, count));
		smlm_ready_report_took(&r, count);
		lines++;
	}
	SMLM_CHECK_EQ(unit, lines, 3);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_spellings),
	SMLM_UNIT_CASE(test_cuts),
	SMLM_UNIT_CASE(test_costs),
	SMLM_UNIT_CASE(test_misspelled),
	SMLM_UNIT_CASE(test_changed),
	SMLM_UNIT_CASE(test_begins_in_a_text),
	SMLM_UNIT_CASE(test_echo),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
