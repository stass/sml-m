/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A line is read in two steps.  parse_line() finds its kind by the tag and
 * takes each field of that kind by its form, all from the format's tables;
 * state_line() then puts the values where the report keeps them.  Between
 * the two the reader checks that the kind may follow the line before.
 */

#include "slot_report.h"
#include "checked_line.h"
#include "loader_line.h"

/* The length of a line that is none, whatever still comes of it. */
#define	NO_LINE		SMLM_SLOT_ANSWER_LINE_BYTES

/*
 * A field as it stands in the line, count bytes at at; number is the value of
 * a word, or the member that a state names.
 */
typedef struct value value_t;

struct value {
	const uint8_t	*at;
	size_t		 count;
	uint32_t	 number;
};

/*
 * A line of the format: its kind, and a value for each field of that kind.  The
 * line of a command's result is an identity line that has the command's number;
 * number is 0 for every other line.
 */
typedef struct line line_t;

struct line {
	smlm_slot_line_kind_t	kind;
	uint32_t		number;
	value_t			values[SMLM_SLOT_LINE_FIELD_COUNT + 1];
};

/* Whether the count bytes at at are the C string text. */
static bool
is_text(const uint8_t *at, size_t count, const char *text)
{
	for (size_t i = 0; i < count; i++)
		if (text[i] == '\0' || at[i] != (uint8_t)text[i])
			return (false);
	return (text[count] == '\0');
}

/* The value of a hex digit, or 16 for a byte that is none. */
static uint32_t
hex_digit(uint8_t c)
{
	if (c >= '0' && c <= '9')
		return ((uint32_t)(c - '0'));
	if (c >= 'a' && c <= 'f')
		return ((uint32_t)(c - 'a') + 10);
#ifdef SMLM_SLOT_SEED_UPPER_HEX
	if (c >= 'A' && c <= 'F')
		return ((uint32_t)(c - 'A') + 10);
#endif
	return (16);
}

/* Reads digits; number keeps the last eight. */
static bool
read_hex(value_t *value)
{
	value->number = 0;
	for (size_t i = 0; i < value->count; i++) {
		uint32_t digit = hex_digit(value->at[i]);

		if (digit > 15)
			return (false);
		value->number = value->number << 4 | digit;
	}
	return (true);
}

/* Whether every byte is printable ASCII from lowest on. */
static bool
is_printable(const value_t *value, uint8_t lowest)
{
#ifdef SMLM_SLOT_SEED_CONTROL_BYTE
	lowest = 0;
#endif
	for (size_t i = 0; i < value->count; i++)
		if (value->at[i] < lowest || value->at[i] > '~')
			return (false);
	return (true);
}

/* Reads the name of a member of the closed set of form. */
static bool
read_state(smlm_slot_form_t form, value_t *value)
{
#define	MATCH(member, name)						\
	if (is_text(value->at, value->count, #name)) {			\
		value->number = (uint32_t)(member);			\
		return (true);						\
	}
	if (form == SMLM_SLOT_FORM_APP_STATE) {
		SMLM_SLOT_APP_STATE_LIST(MATCH)
	} else if (form == SMLM_SLOT_FORM_PROCESS_STATE) {
		SMLM_SLOT_PROCESS_STATE_LIST(MATCH)
	} else if (form == SMLM_SLOT_FORM_YES_OR_NO) {
		SMLM_SLOT_YES_OR_NO_LIST(MATCH)
	} else if (form == SMLM_SLOT_FORM_STORE_STATE) {
		SMLM_SLOT_STORE_STATE_LIST(MATCH)
	}
#undef MATCH
	return (false);
}

/*
 * The bytes that the spelling at the start of the count bytes at at takes, and the
 * byte that it spells, or 0 for none.  Each byte has one spelling, so a byte that has a
 * shorter one is not read from its hex digits.
 */
static size_t
read_spelling(const uint8_t *at, size_t count, uint8_t *byte)
{
	uint32_t high, low;

	if (at[0] < ' ' || at[0] > '~')
		return (0);
	*byte = at[0];
	if (at[0] != '\\')
		return (1);
	if (count > 1 && (at[1] == '\\' || at[1] == 'n')) {
		*byte = at[1] == 'n' ? '\n' : '\\';
		return (2);
	}
	if (count < 4 || at[1] != 'x')
		return (0);
	high = hex_digit(at[2]);
	low = hex_digit(at[3]);
	if (high > 15 || low > 15)
		return (0);
	*byte = (uint8_t)(high << 4 | low);
#ifndef SMLM_SLOT_SEED_ANY_SPELLING
	/* Seeded fault: without this, a byte has two spellings. */
	if (*byte == '\n' || (*byte >= ' ' && *byte <= '~'))
		return (0);
#endif
	return (4);
}

/* Whether value is a mark and a text by its spellings. */
static bool
is_escaped(const value_t *value)
{
	uint8_t byte;
	size_t taken;

	if (value->at[0] != SMLM_SLOT_TEXT_WHOLE[0] &&
	    value->at[0] != SMLM_SLOT_TEXT_CUT[0])
		return (false);
	for (size_t i = 1; i < value->count; i += taken) {
		taken = read_spelling(value->at + i, value->count - i, &byte);
		if (taken == 0)
			return (false);
	}
	return (true);
}

/* Reads value, whose place in the line is set, as the format's form. */
static bool
read_value(smlm_slot_form_t form, const smlm_slot_form_info_t *info,
    value_t *value)
{
	if (value->count < info->least || value->count > info->most)
		return (false);
	switch (info->alphabet) {
	case SMLM_SLOT_ALPHABET_HEX:
		return (read_hex(value));
	case SMLM_SLOT_ALPHABET_VISIBLE:
		return (is_printable(value, '!'));
	case SMLM_SLOT_ALPHABET_PRINTABLE:
		return (is_printable(value, ' '));
	case SMLM_SLOT_ALPHABET_STATE:
		return (read_state(form, value));
	case SMLM_SLOT_ALPHABET_ESCAPED:
		return (is_escaped(value));
	}
	return (false);
}

/* The kind whose tag is the count bytes at at, or 0. */
static smlm_slot_line_kind_t
kind_of_tag(const uint8_t *at, size_t count)
{
	smlm_slot_line_kind_info_t info;

#define	MATCH(member, name)						\
	if (smlm_slot_line_kind_lookup((member), &info) &&		\
	    is_text(at, count, info.tag))				\
		return (member);
	SMLM_SLOT_LINE_KIND_LIST(MATCH)
#undef MATCH
	return ((smlm_slot_line_kind_t)0);
}

/* The field of kind at position with its form, or 0 when it has none. */
static smlm_slot_line_field_t
field_at(smlm_slot_line_kind_t kind, uint32_t position, smlm_slot_form_t *form)
{
	smlm_slot_line_field_info_t info;

#define	MATCH(member, name)						\
	if (smlm_slot_line_field_lookup((member), &info) &&		\
	    info.kind == kind && info.position == position) {		\
		*form = info.form;					\
		return (member);					\
	}
	SMLM_SLOT_LINE_FIELD_LIST(MATCH)
#undef MATCH
	return ((smlm_slot_line_field_t)0);
}

/* Where the word that starts at at ends: at a space or at count. */
static size_t
word_end(const uint8_t *bytes, size_t at, size_t count)
{
	while (at < count && bytes[at] != ' ')
		at++;
	return (at);
}

/* Whether a field of that alphabet is the rest of the line, its spaces among it. */
static bool
holds_spaces(smlm_slot_alphabet_t alphabet)
{
	return (alphabet == SMLM_SLOT_ALPHABET_PRINTABLE ||
	    alphabet == SMLM_SLOT_ALPHABET_ESCAPED);
}

/* Reads a line of count bytes, its newline left out. */
static bool
parse_line(const uint8_t *bytes, size_t count, line_t *line)
{
	size_t at = word_end(bytes, 0, count);
	smlm_slot_line_field_t field;
	smlm_slot_form_info_t info;
	smlm_slot_form_t form;

	line->kind = kind_of_tag(bytes, at);
	line->number = SMLM_SLOT_NO_NUMBER;
	if (line->kind == 0)
		return (false);
	for (uint32_t position = 1;
	    (field = field_at(line->kind, position, &form)) != 0; position++) {
		value_t *value = &line->values[field];
		size_t end;

		if (at == count || !smlm_slot_form_lookup(form, &info))
			return (false);
		at++;
		end = holds_spaces(info.alphabet) ? count :
		    word_end(bytes, at, count);
		*value = (value_t){ .at = bytes + at, .count = end - at };
		if (!read_value(form, &info, value))
			return (false);
		at = end;
	}
	return (at == count);
}

/* ---- what the program says ---------------------------------------------- */

static bool
is_said(smlm_slot_line_kind_t kind)
{
	return (kind == SMLM_SLOT_LINE_KIND_TEXT ||
	    kind == SMLM_SLOT_LINE_KIND_BARE_COUNT);
}

/* The value of sixteen hex digits. */
static uint64_t
long_word(const value_t *value)
{
	uint64_t number = 0;

	for (size_t i = 0; i < value->count; i++)
		number = number << 4 | hex_digit(value->at[i]);
	return (number);
}

/* Whether the check that the line of count bytes states is its own. */
static bool
check_holds(const uint8_t *bytes, size_t count, const line_t *line)
{
#ifdef SMLM_SLOT_SEED_CHECK
	(void)bytes;
	(void)count;
	(void)line;
	return (true);
#else
	const smlm_slot_line_field_t field =
	    line->kind == SMLM_SLOT_LINE_KIND_TEXT ?
	    SMLM_SLOT_LINE_FIELD_TEXT_CHECK :
	    SMLM_SLOT_LINE_FIELD_BARE_COUNT_CHECK;

	return (line->values[field].number ==
	    smlm_line_check(bytes, count, word_end(bytes, 0, count)));
#endif
}

/* What a line of that kind says; its text takes no more room than its spelling. */
static void
read_said(const line_t *line, smlm_slot_said_t *out)
{
	const value_t *said = &line->values[SMLM_SLOT_LINE_FIELD_TEXT_SAID];

	*out = (smlm_slot_said_t){ .kind = line->kind };
	if (line->kind == SMLM_SLOT_LINE_KIND_BARE_COUNT) {
		out->number = long_word(
		    &line->values[SMLM_SLOT_LINE_FIELD_BARE_COUNT_NUMBER]);
		return;
	}
	out->number = long_word(&line->values[SMLM_SLOT_LINE_FIELD_TEXT_NUMBER]);
	out->slot = line->values[SMLM_SLOT_LINE_FIELD_TEXT_SLOT].number;
	out->cut = said->at[0] == SMLM_SLOT_TEXT_CUT[0];
	for (size_t i = 1; i < said->count;)
		i += read_spelling(said->at + i, said->count - i,
		    &out->text.untrusted[out->text.count++]);
}

/* ---- a report ------------------------------------------------------------ */

/*
 * Reads a line of count bytes, its newline left out, as the line of a command's
 * result, which stands for an identity line.
 */
static bool
parse_result(uint8_t *bytes, size_t count, line_t *line)
{
	smlm_loader_line_t result;
	value_t *values = line->values;

	if (!smlm_loader_line_read(bytes, count, SMLM_SLOT_SIDE_TO_HOST,
	    &result) || result.kind != SMLM_SLOT_LOADER_LINE_RESULT ||
	    result.number == SMLM_SLOT_NO_NUMBER)
		return (false);
	line->kind = SMLM_SLOT_LINE_KIND_IDENTITY;
	line->number = result.number;
	values[SMLM_SLOT_LINE_FIELD_IDENTITY_FORMAT].number = result.format;
	values[SMLM_SLOT_LINE_FIELD_IDENTITY_VERSION] = (value_t){
	    .at = result.version.untrusted, .count = result.version.count };
	values[SMLM_SLOT_LINE_FIELD_IDENTITY_BOARD] = (value_t){
	    .at = result.board.untrusted, .count = result.board.count };
	return (true);
}

/* A value holds less than a line, so it fits with its zero byte. */
static smlm_slot_text_t
text_of(const value_t *value)
{
	smlm_slot_text_t text = { 0 };

	__builtin_memcpy(text.untrusted, value->at, value->count);
	return (text);
}

static smlm_slot_identity_t
identity_of(const line_t *line)
{
	const value_t *values = line->values;

	return ((smlm_slot_identity_t){
		.format = values[SMLM_SLOT_LINE_FIELD_IDENTITY_FORMAT].number,
		.version = text_of(&values[SMLM_SLOT_LINE_FIELD_IDENTITY_VERSION]),
		.board = text_of(&values[SMLM_SLOT_LINE_FIELD_IDENTITY_BOARD]),
	});
}

/* The form gives a digest two digits for each byte. */
static void
read_digest(const value_t *value, uint8_t digest[SMLM_SLOT_HEADER_DIGEST_SIZE])
{
	for (size_t i = 0; i < SMLM_SLOT_HEADER_DIGEST_SIZE &&
	    2 * i + 1 < value->count; i++)
		digest[i] = (uint8_t)(hex_digit(value->at[2 * i]) << 4 |
		    hex_digit(value->at[2 * i + 1]));
}

/* Whether a line of kind to may stand after one of kind from. */
static bool
may_follow(smlm_slot_line_kind_t from, smlm_slot_line_kind_t to)
{
#ifdef SMLM_SLOT_SEED_ORDER
	(void)from;
	(void)to;
	return (true);
#else
	smlm_slot_line_order_info_t info;

#define	MATCH(member, name)						\
	if (smlm_slot_line_order_lookup((member), &info) &&		\
	    info.from == from && info.to == to)				\
		return (true);
	SMLM_SLOT_LINE_ORDER_LIST(MATCH)
#undef MATCH
	return (false);
#endif
}

/*
 * Adds a process line's slot; false when the report has no room, or a slot
 * that is not past the one before.
 */
static bool
add_process(smlm_slot_report_t *report, const value_t *values)
{
	uint32_t slot = values[SMLM_SLOT_LINE_FIELD_PROCESS_SLOT].number;
	uint32_t count = report->process_count;

	if (count == SMLM_SLOT_REPORT_PROCESSES ||
	    (count > 0 && slot <= report->processes[count - 1].slot))
		return (false);
	report->processes[report->process_count++] = (smlm_slot_process_t){
		.slot = slot,
		.class_number = values[SMLM_SLOT_LINE_FIELD_PROCESS_CLASS].number,
		.state = (smlm_slot_process_state_t)
		    values[SMLM_SLOT_LINE_FIELD_PROCESS_STATE].number,
		.restarts = values[SMLM_SLOT_LINE_FIELD_PROCESS_RESTARTS].number,
		.faults = values[SMLM_SLOT_LINE_FIELD_PROCESS_FAULTS].number,
	};
	return (true);
}

/* Adds one of the board's names; false when the report has no room. */
static bool
add_name(smlm_slot_report_t *report, const value_t *values)
{
	if (report->name_count == SMLM_SLOT_REPORT_NAMES)
		return (false);
	report->names[report->name_count++] =
	    text_of(&values[SMLM_SLOT_LINE_FIELD_NAME_ENTRY]);
	return (true);
}

/*
 * Says of the last process how it ended; false when there is none, or for a fault
 * where its slot counts none.
 */
static bool
end_process(smlm_slot_report_t *report, const line_t *line)
{
	const value_t *values = line->values;
	smlm_slot_process_t *process;

	if (report->process_count == 0)
		return (false);
	process = &report->processes[report->process_count - 1];
	process->end = line->kind;
	if (line->kind == SMLM_SLOT_LINE_KIND_FAULTED) {
		if (process->faults == 0)
			return (false);
		process->fault =
		    text_of(&values[SMLM_SLOT_LINE_FIELD_FAULTED_FAULT]);
		process->offset =
		    values[SMLM_SLOT_LINE_FIELD_FAULTED_OFFSET].number;
	}
	return (true);
}

/* Adds a caller to the last process; false when the report has no room. */
static bool
add_caller(smlm_slot_report_t *report, const value_t *values)
{
	smlm_slot_process_t *process;

	if (report->process_count == 0)
		return (false);
	process = &report->processes[report->process_count - 1];
	if (process->caller_count == SMLM_SLOT_REPORT_CALLERS)
		return (false);
	process->callers[process->caller_count++] =
	    values[SMLM_SLOT_LINE_FIELD_CALLER_OFFSET].number;
	return (true);
}

/* What the app's rows line says. */
static smlm_slot_rows_t
rows_of(const value_t *values)
{
	return ((smlm_slot_rows_t){
		.said = true,
		.room = values[SMLM_SLOT_LINE_FIELD_ROWS_ROOM].number,
		.full = values[SMLM_SLOT_LINE_FIELD_ROWS_FULL].number ==
		    SMLM_SLOT_YES_OR_NO_YES,
		.dropped = values[SMLM_SLOT_LINE_FIELD_ROWS_DROPPED].number ==
		    SMLM_SLOT_YES_OR_NO_YES,
		.ended = values[SMLM_SLOT_LINE_FIELD_ROWS_ENDED].number ==
		    SMLM_SLOT_YES_OR_NO_YES,
	});
}

/* Says of the radio that it started. */
static void
start_radio(smlm_slot_report_t *report, const line_t *line)
{
	const value_t *values = line->values;

	report->radio.state = line->kind;
	report->radio.name_end =
	    values[SMLM_SLOT_LINE_FIELD_STARTED_NAME_END].number;
	report->radio.refused =
	    values[SMLM_SLOT_LINE_FIELD_STARTED_REFUSED].number;
}

/*
 * Puts in report what line states; false when the report has no room, or for a
 * line that says that none was left out or that some were from a report with
 * room.
 */
static bool
state_line(smlm_slot_report_t *report, const line_t *line)
{
	const value_t *values = line->values;

	switch (line->kind) {
	case SMLM_SLOT_LINE_KIND_IDENTITY:
#ifndef SMLM_SLOT_SEED_KEEP_REPORT
		*report = (smlm_slot_report_t){ 0 };
#endif
		report->identity = identity_of(line);
		report->number = line->number;
		return (true);
	case SMLM_SLOT_LINE_KIND_NONE:
		report->slot = SMLM_SLOT_SLOT_STATE_NONE;
		return (true);
	case SMLM_SLOT_LINE_KIND_FOREIGN:
		report->slot = SMLM_SLOT_SLOT_STATE_FOREIGN;
		return (true);
	case SMLM_SLOT_LINE_KIND_PRESENT:
		report->slot = SMLM_SLOT_SLOT_STATE_PRESENT;
		read_digest(&values[SMLM_SLOT_LINE_FIELD_PRESENT_DIGEST],
		    report->digest);
		return (true);
	case SMLM_SLOT_LINE_KIND_FAILED:
		report->failed = true;
		return (true);
	case SMLM_SLOT_LINE_KIND_DAMAGED:
		report->load = line->kind;
		return (true);
	case SMLM_SLOT_LINE_KIND_REFUSED:
		report->load = line->kind;
		report->rule = text_of(&values[SMLM_SLOT_LINE_FIELD_REFUSED_RULE]);
		return (true);
	case SMLM_SLOT_LINE_KIND_NEED:
		report->has_need = true;
		report->need = values[SMLM_SLOT_LINE_FIELD_NEED_NUMBER].number;
		return (true);
	case SMLM_SLOT_LINE_KIND_CALLER:
		return (add_caller(report, values));
	case SMLM_SLOT_LINE_KIND_HOLDER:
		report->held_by = line->kind;
		report->holder = values[SMLM_SLOT_LINE_FIELD_HOLDER_NUMBER].number;
		return (true);
	case SMLM_SLOT_LINE_KIND_RESERVED:
		report->held_by = line->kind;
		return (true);
	case SMLM_SLOT_LINE_KIND_TAKES:
		report->takes_bytes =
		    values[SMLM_SLOT_LINE_FIELD_TAKES_BYTES].number;
		/* A device that takes nothing is not what does not fit. */
		return (report->takes_bytes != 0);
	case SMLM_SLOT_LINE_KIND_NAME:
		return (add_name(report, values));
	case SMLM_SLOT_LINE_KIND_APP:
		report->load = line->kind;
		report->app = (smlm_slot_app_state_t)
		    values[SMLM_SLOT_LINE_FIELD_APP_STATE].number;
		report->given_heap_bytes =
		    values[SMLM_SLOT_LINE_FIELD_APP_HEAP].number;
		return (true);
	case SMLM_SLOT_LINE_KIND_PROCESS:
		return (add_process(report, values));
	case SMLM_SLOT_LINE_KIND_RETURNED:
	case SMLM_SLOT_LINE_KIND_FAULTED:
	case SMLM_SLOT_LINE_KIND_ENDED:
		return (end_process(report, line));
	case SMLM_SLOT_LINE_KIND_MORE:
		report->left_out = values[SMLM_SLOT_LINE_FIELD_MORE_COUNT].number;
		return (report->left_out != 0 &&
		    report->process_count == SMLM_SLOT_REPORT_PROCESSES);
	case SMLM_SLOT_LINE_KIND_STORE:
		report->store.state = (smlm_slot_store_state_t)
		    values[SMLM_SLOT_LINE_FIELD_STORE_STATE].number;
		report->store.pace_s =
		    values[SMLM_SLOT_LINE_FIELD_STORE_PACE].number;
		return (true);
	case SMLM_SLOT_LINE_KIND_ROWS:
		report->rows = rows_of(values);
		/* A full board has room for no row. */
		return (!report->rows.full || report->rows.room == 0);
	case SMLM_SLOT_LINE_KIND_SILENT:
		report->radio.state = line->kind;
		return (true);
	case SMLM_SLOT_LINE_KIND_STARTED:
		start_radio(report, line);
		return (true);
	case SMLM_SLOT_LINE_KIND_ADVERTISES:
	case SMLM_SLOT_LINE_KIND_CONNECTED:
		report->radio.link = line->kind;
		return (true);
	case SMLM_SLOT_LINE_KIND_OUTSTANDING:
		report->radio.outstanding = true;
		return (true);
	case SMLM_SLOT_LINE_KIND_UNFIT:
		/* Nothing was read of the slot, so its state stays unsaid. */
		return (true);
	case SMLM_SLOT_LINE_KIND_CLOSE:
		return (true);
	case SMLM_SLOT_LINE_KIND_TEXT:
	case SMLM_SLOT_LINE_KIND_BARE_COUNT:
		/* The program's own words, which the report states nothing of. */
		return (false);
	}
	return (false);
}

void
smlm_slot_reader_begin(smlm_slot_reader_t *reader)
{
	*reader = (smlm_slot_reader_t){ 0 };
#ifndef SMLM_SLOT_SEED_FIRST_LINE
	/* Seeded fault: without this, the rest of a line is a line. */
	reader->length = NO_LINE;
#endif
}

/*
 * Takes a line of what the program says.  A report has it only in its place, and no more
 * texts than a queue holds.
 */
static smlm_slot_reading_t
take_said(smlm_slot_reader_t *reader, const line_t *line)
{
	const bool text = line->kind == SMLM_SLOT_LINE_KIND_TEXT;

	read_said(line, &reader->said);
	if (reader->last == 0)
		return (SMLM_SLOT_READING_SAID);
	if (!may_follow(reader->last, line->kind) ||
	    (text && reader->texts == SMLM_SLOT_REPORT_TEXTS)) {
		reader->last = (smlm_slot_line_kind_t)0;
		return (SMLM_SLOT_READING_SAID);
	}
	reader->texts += text ? 1 : 0;
	reader->last = line->kind;
	return (SMLM_SLOT_READING_SAID);
}

/* Takes the line of length bytes that a newline ended. */
static smlm_slot_reading_t
take_line(smlm_slot_reader_t *reader, size_t length)
{
	line_t line;
	bool parsed = parse_line(reader->line, length, &line) ||
	    parse_result(reader->line, length, &line);
	bool opens = parsed && line.kind == SMLM_SLOT_LINE_KIND_IDENTITY;

	if (parsed && is_said(line.kind) &&
	    check_holds(reader->line, length, &line))
		return (take_said(reader, &line));
	if (!opens && reader->last == 0)
		return (SMLM_SLOT_READING_MORE);
	if (!parsed || (!opens && !may_follow(reader->last, line.kind)) ||
	    !state_line(&reader->report, &line)) {
		reader->last = (smlm_slot_line_kind_t)0;
		return (SMLM_SLOT_READING_BROKEN);
	}
	if (opens)
		reader->texts = 0;
	if (opens && reader->report.identity.format != SMLM_SLOT_FORMAT) {
		reader->last = (smlm_slot_line_kind_t)0;
		return (SMLM_SLOT_READING_OTHER_FORMAT);
	}
	if (line.kind == SMLM_SLOT_LINE_KIND_CLOSE) {
		reader->last = (smlm_slot_line_kind_t)0;
		return (SMLM_SLOT_READING_WHOLE);
	}
	reader->last = line.kind;
	return (SMLM_SLOT_READING_MORE);
}

smlm_slot_reading_t
smlm_slot_reader_take(smlm_slot_reader_t *reader, uint8_t byte)
{
	size_t length = reader->length;

	if (byte != '\n') {
		if (length < NO_LINE)
			reader->line[reader->length++] = byte;
		return (SMLM_SLOT_READING_MORE);
	}
	reader->length = 0;
	if (length < NO_LINE)
		return (take_line(reader, length));
	if (reader->last == 0)
		return (SMLM_SLOT_READING_MORE);
	reader->last = (smlm_slot_line_kind_t)0;
	return (SMLM_SLOT_READING_BROKEN);
}

bool
smlm_slot_read_identity(const uint8_t *bytes, size_t count,
    smlm_slot_identity_t *out)
{
	size_t length = 0;
	line_t line;

	while (length < count && bytes[length] != '\n')
		length++;
#ifndef SMLM_SLOT_SEED_NO_NEWLINE
	if (length == count)
		return (false);
#endif
	if (!parse_line(bytes, length, &line))
		return (false);
	if (line.kind != SMLM_SLOT_LINE_KIND_IDENTITY)
#ifdef SMLM_SLOT_SEED_ANY_KIND
		return (true);
#else
		return (false);
#endif
	*out = identity_of(&line);
	return (true);
}
