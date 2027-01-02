/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The readers of what the ready-made firmware says: the identity line, from
 * the console or from the board's flash, and the report that the identity line
 * opens; and the lines of what a program says, in a report and between two.
 * Every byte is untrusted input.  A reader takes the lines of the slot's format
 * alone, in the order the format gives, and holds one line, one report and one text,
 * whatever arrives.  Freestanding, with no static state.
 */

#ifndef SMLM_SLOT_REPORT_H
#define SMLM_SLOT_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlm_slot.h"

/*
 * Text that a board wrote, ended by a zero byte.  It is printable ASCII, and
 * nothing else is known of it: it goes to a terminal only escaped.
 */
typedef struct smlm_slot_text smlm_slot_text_t;

struct smlm_slot_text {
	char	untrusted[SMLM_SLOT_LINE_BYTES];
};

typedef struct smlm_slot_identity smlm_slot_identity_t;

struct smlm_slot_identity {
	uint32_t		format;
	smlm_slot_text_t	version;
	smlm_slot_text_t	board;
};

/*
 * A process slot.  end is how the process last ended, as the kind of the line
 * that says it (returned, faulted, ended), or 0 for one that has not; fault,
 * offset and callers, the places where its callers would have gone on, the
 * innermost first, are a faulted one's.  faults counts the processes that a fault
 * has ended in the slot.
 */
typedef struct smlm_slot_process smlm_slot_process_t;

struct smlm_slot_process {
	uint32_t			slot;
	uint32_t			class_number;
	smlm_slot_process_state_t	state;
	uint32_t			restarts;
	uint32_t			faults;
	smlm_slot_line_kind_t		end;
	smlm_slot_text_t		fault;
	uint32_t			offset;
	uint32_t			caller_count;
	uint32_t			callers[SMLM_SLOT_REPORT_CALLERS];
};

/*
 * What a report says of the values that the app keeps: said only of an app with one.
 * state is the worst that this start has met, or 0 unsaid, and pace_s the seconds in which
 * powered time earns a save.
 */
typedef struct smlm_slot_store smlm_slot_store_t;

struct smlm_slot_store {
	smlm_slot_store_state_t	state;
	uint32_t		pace_s;
};

/*
 * What a report says of the rows that the app's table keeps: said only of an app with
 * one.  room is how many more rows fit, and the rest tells what has come about since the
 * board started: no room is left, rows were dropped, and no row is written any more.
 */
typedef struct smlm_slot_rows smlm_slot_rows_t;

struct smlm_slot_rows {
	bool		said;
	uint32_t	room;
	bool		full;
	bool		dropped;
	bool		ended;
};

/*
 * What a report says of the firmware's radio.  state is the kind of the line
 * that says whether it started, silent or started, or 0 of a firmware without
 * one.  The rest is of one that started: name_end is the number whose four
 * upper-case hex digits end the board's default name, refused counts the
 * notifications that the radio's stack refused, link is advertises, connected or
 * 0 for neither, and outstanding says that the radio has not taken the last
 * update of the advertisement.
 */
typedef struct smlm_slot_radio smlm_slot_radio_t;

struct smlm_slot_radio {
	smlm_slot_line_kind_t	state;
	uint32_t		name_end;
	uint32_t		refused;
	smlm_slot_line_kind_t	link;
	bool			outstanding;
};

/*
 * A report.  number is that of the command which the board's start ended, or 0
 * for a start that ended none.  digest and load are a present slot's: load is
 * the kind of the line that gives the load's outcome, damaged, refused or app.
 * A refused image has rule and, if has_need, need; held_by is then holder,
 * with the need holder, or reserved, or 0 when the refusal is not of a thing
 * in use; takes_bytes is the storage of the need's device, where that takes the
 * most of an image that does not fit; and names are the board's.  An admitted app
 * has app, its processes, of which the board left left_out unsaid, and
 * given_heap_bytes, the heap of each process whose class leaves its size to the
 * board, zero where none does.  radio is said whatever the slot holds.  A member
 * that the report did not state is zero: slot is in a whole report only where the
 * board's flash is too small for its firmware, which then reads nothing of the slot.
 */
typedef struct smlm_slot_report smlm_slot_report_t;

struct smlm_slot_report {
	smlm_slot_identity_t	identity;
	uint32_t		number;
	smlm_slot_slot_state_t	slot;
	uint8_t			digest[SMLM_SLOT_HEADER_DIGEST_SIZE];
	bool			failed;
	smlm_slot_line_kind_t	load;
	smlm_slot_text_t	rule;
	bool			has_need;
	uint32_t		need;
	smlm_slot_line_kind_t	held_by;
	uint32_t		holder;
	uint32_t		takes_bytes;
	uint32_t		name_count;
	smlm_slot_text_t	names[SMLM_SLOT_REPORT_NAMES];
	smlm_slot_app_state_t	app;
	uint32_t		given_heap_bytes;
	uint32_t		process_count;
	smlm_slot_process_t	processes[SMLM_SLOT_REPORT_PROCESSES];
	uint32_t		left_out;
	smlm_slot_store_t	store;
	smlm_slot_rows_t	rows;
	smlm_slot_radio_t	radio;
};

/*
 * A program's text: count bytes of any value, zero among them, so they go to a terminal
 * only escaped.
 */
typedef struct smlm_slot_said_text {
	size_t	count;
	uint8_t	untrusted[SMLM_SLOT_TEXT_ROOM_BYTES];
} smlm_slot_said_text_t;

/*
 * What a line of the program's own says.  Of the kind text it is a record: number
 * counts the texts that the program had said before it, slot is the process that said
 * it, and text is what it said, of which cut says that it went on.  Of the kind
 * bare_count it says that the program has said number texts so far, and the rest is
 * zero.
 */
typedef struct smlm_slot_said smlm_slot_said_t;

struct smlm_slot_said {
	smlm_slot_line_kind_t	kind;
	uint64_t		number;
	uint32_t		slot;
	bool			cut;
	smlm_slot_said_text_t	text;
};

/* What one more byte made of the bytes so far. */
typedef enum smlm_slot_reading {
	/* No report has ended. */
	SMLM_SLOT_READING_MORE,
	/* The byte ended a report, which the reader's report holds. */
	SMLM_SLOT_READING_WHOLE,
	/* A line that has no place in the report: the report is lost. */
	SMLM_SLOT_READING_BROKEN,
	/* A report of another format: only the report's identity is filled. */
	SMLM_SLOT_READING_OTHER_FORMAT,
	/*
	 * The byte ended a line of what the program says, which the reader's said
	 * holds.  It counts wherever it stands; a report in which it has no place
	 * is lost, as a broken one is.
	 */
	SMLM_SLOT_READING_SAID,
} smlm_slot_reading_t;

/*
 * A reader of a stream of reports.  Its report is to be read only when a byte
 * gave WHOLE, or for its identity OTHER_FORMAT, its said only when one gave SAID,
 * and each before the next byte.  last is the kind of the report's last line, or 0
 * outside a report, and texts how many the report has had.  line holds the start of the
 * line that is arriving, whose room is that of every line a board says; of one past its
 * room, and of the one that the stream began in, length says that it is none.
 */
typedef struct smlm_slot_reader smlm_slot_reader_t;

struct smlm_slot_reader {
	smlm_slot_report_t	report;
	smlm_slot_said_t	said;
	smlm_slot_line_kind_t	last;
	uint32_t		texts;
	size_t			length;
	uint8_t			line[SMLM_SLOT_ANSWER_LINE_BYTES];
};

/*
 * Prepares a reader for a stream that may begin anywhere: what stands before its first
 * newline may be the rest of a program's text and is no line, whatever it spells.
 */
void	smlm_slot_reader_begin(smlm_slot_reader_t *reader);

/*
 * Takes the stream's next byte.  Bytes outside a report are passed over, and
 * an identity line starts a report wherever it stands, as does the line of a
 * command's result in its place.
 */
smlm_slot_reading_t	smlm_slot_reader_take(smlm_slot_reader_t *reader,
    uint8_t byte);

/*
 * Reads the identity line, of any format, at the start of the count bytes, as
 * the board's flash holds it; what follows its newline is not looked at.
 * False, with *out unchanged, when no identity line stands there.  Only a line
 * whose format is SMLM_SLOT_FORMAT is of a board whose slot the tables describe.
 */
bool	smlm_slot_read_identity(const uint8_t *bytes, size_t count,
    smlm_slot_identity_t *out);

#endif /* !SMLM_SLOT_REPORT_H */
