/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A board on a serial port (serial_board.h). */

#include <string.h>

#include "board_find.h"
#include "board_lines.h"
#include "loader_line.h"
#include "serial_board.h"

/* Waits, in milliseconds, and how often a command is begun. */
enum {
	POLL_MS = 100,
	/* A reset into the loader and its first line. */
	OPENING_MS = 3000,
	/* A frame's way, the memory's work and the answer's way. */
	ANSWER_MS = 1000,
	/* The board's restart, its look at the program, and a report. */
	RESULT_MS = 4000,
	/* All of one try: the loader's own life ends it sooner. */
	TRY_MS = SMLM_SLOT_LOAD_DEADLINE_MS + RESULT_MS,
	TRIES = 5,
	/* The board's watchdog, and a start after it. */
	WATCHDOG_MS = 8000 + 1000,
	/*
	 * What each wait for a reset is longer by where the port goes with the
	 * board: the board's own loader and its start, the computer's work on
	 * the device that comes back, and an opening line's interval.
	 */
	RETURN_MS = 6000,
	/*
	 * The same of the watch, whose maker's loader has each reset first and whose
	 * link is made anew; and what a frame and its answer take over the air.
	 */
	WATCH_RETURN_MS = 15000,
	WATCH_ANSWER_MS = 3000,
};

/* ---- the port ------------------------------------------------------------ */

bool
serial_board_open(board_t *b)
{
	board_port_t ignored;

	if (b->port == -1)
		b->port = b->host->open_port(b->host->context, &b->where,
		    &ignored);
	return (b->port != -1);
}

void
serial_board_close(board_t *b)
{
	if (b->port != -1)
		b->host->close_port(b->host->context, b->port);
	b->port = -1;
}

board_end_t
serial_board_lost(board_t *b)
{
	serial_board_close(b);
	if (!b->out->watch)
		return (BOARD_PORT_LOST);
	switch (b->host->watch_end(b->host->context)) {
	case WATCH_END_REFUSED:
		return (BOARD_WATCH_REFUSED);
	case WATCH_END_OFF:
		return (BOARD_WATCH_OFF);
	case WATCH_END_NONE:
		return (BOARD_WATCH_NONE);
	case WATCH_END_SEVERAL:
		return (BOARD_WATCH_SEVERAL);
	case WATCH_END_GONE:
		return (BOARD_WATCH_GONE);
	case WATCH_END_CLOSED:
	case WATCH_END_FAILED:
		break;
	}
	return (BOARD_WATCH_FAILED);
}

/*
 * What has gone comes back as another attachment, and is the board's port only at
 * the board's place: others of its kind may be anywhere.
 */
bool
serial_board_attached(board_t *b)
{
	serial_ports_t ports;

	if (b->port != -1)
		return (true);
	/* The port is gone, so its board's processes end anew from here on. */
	b->out->was.process_count = 0;
	if (!b->host->ports(b->host->context, &ports))
		return (false);
	for (size_t i = 0; i < ports.count && i < SERIAL_PORTS_KEPT; i++) {
		if (ports.items[i].bridge != b->where.bridge)
			continue;
#ifndef SMLM_SERIAL_SEED_ANY_PLACE
		/* Seeded fault: without this, any board of the kind is taken. */
		if (strcmp(ports.items[i].place, b->where.place) != 0)
			continue;
#endif
		b->where = ports.items[i];
		return (true);
	}
	return (false);
}

/* ---- the load ------------------------------------------------------------ */

/*
 * A command's talk with the board.  number is the command's, of the watch the one
 * that its loader said last, and SMLM_SLOT_NO_NUMBER before.  asked: a request went
 * out.  started: an end was sent, in this try or an earlier one, so the program may have been started, and the watchdog of a board
 * that hangs on it has come by watched.  until is the end of the try.  said is
 * the line that was taken last.  bytes holds what the port gave, of which at
 * were taken.  unheard: the port came back, and nothing on it has said yet who
 * the board is.  Through all of it out->end is what is known should nothing more
 * come.
 */
typedef struct talk {
	board_t			*b;
	uint32_t		 number;
	bool			 asked;
	bool			 started;
	int64_t			 watched;
	int64_t			 until;
	board_said_t		 said;
	board_lines_t		 lines;
	smlm_slot_reader_t	 reports;
	uint8_t			 bytes[256];
	size_t			 at;
	size_t			 count;
	bool			 unheard;
} talk_t;

/* What a step led to: the next step, another try, or the command's end. */
typedef enum step {
	STEP_ON,
	STEP_AGAIN,
	STEP_OVER,
} step_t;

/* The command is over, out->end being how. */
static step_t
over(talk_t *t, board_end_t end)
{
	t->b->out->end = end;
	return (STEP_OVER);
}

/*
 * Takes the identity from the last line, which has one, for the outcome's.  The
 * command is over if it is not that of the board that was chosen.
 */
static step_t
confirm(talk_t *t)
{
	t->b->out->identity = t->said.identity;
	return (board_is_confirmed(t->b, &t->said.identity) ? STEP_ON :
	    over(t, BOARD_OTHER_NAME));
}

/* What a wait for a reset of the board is longer by. */
static int
return_ms(const talk_t *t)
{
	return (t->b->out->watch ? WATCH_RETURN_MS :
	    t->b->where.bridge->leaves ? RETURN_MS : 0);
}

static int
answer_ms(const talk_t *t)
{
	return (t->b->out->watch ? WATCH_ANSWER_MS : ANSWER_MS);
}

/* Whether a line or a report with that number is of this command. */
static bool
is_ours(const talk_t *t, uint32_t number)
{
#ifndef SMLM_SERIAL_SEED_UNNUMBERED
	/* Seeded fault: without this, any start's report is the watch's result. */
	if (number == SMLM_SLOT_NO_NUMBER)
		return (false);
#endif
	return (number == t->number);
}

/*
 * The port went away.  A board that takes its own along is waited for until then
 * and opened as it is back at its place; what it said before is over.  Before the
 * request no reset is due, so what is back then can be any board.
 */
static step_t
come_back(talk_t *t, int64_t until)
{
	board_t *const b = t->b;

	if (!b->where.bridge->leaves || !t->asked)
		return (over(t, serial_board_lost(b)));
	serial_board_close(b);
	while (!serial_board_attached(b) || !serial_board_open(b)) {
		if (b->host->interrupted(b->host->context))
			return (over(t, BOARD_INTERRUPTED));
		if (board_now(b) >= until)
			return (STEP_AGAIN);
		b->host->sleep_ms(b->host->context, POLL_MS);
	}
	board_lines_begin(&t->lines);
	smlm_slot_reader_begin(&t->reports);
	t->at = t->count = 0;
	t->unheard = true;
	return (STEP_ON);
}

/* Reads what has come by then: again when nothing has. */
static step_t
read_more(talk_t *t, int64_t until)
{
	const board_host_t *const host = t->b->host;
	const int64_t left = until - board_now(t->b);
	int count;

	if (host->interrupted(host->context))
		return (over(t, BOARD_INTERRUPTED));
	if (left <= 0)
		return (STEP_AGAIN);
	if (t->b->port == -1)
		return (come_back(t, until));
	count = host->read_port(host->context, t->b->port, t->bytes,
	    sizeof(t->bytes), left < POLL_MS ? (int)left : POLL_MS);
	if (count == BOARD_CONSOLE_LOST)
		return (come_back(t, until));
	t->at = 0;
	t->count = (size_t)count;
	return (STEP_ON);
}

/*
 * What a whole report says of the command: on when it says nothing of it, or
 * that its program has yet to start.
 */
static step_t
take_report(talk_t *t)
{
	const smlm_slot_report_t *const report = &t->reports.report;
	board_t *const b = t->b;

#ifndef SMLM_SERIAL_SEED_ANY_REPORT
	/* Seeded fault: without this, a report of any start tells the result. */
	if (!is_ours(t, report->number))
		return (STEP_ON);
#endif
	b->out->report = *report;
	b->out->end = board_judge(b, report);
	return (b->out->end == BOARD_NOT_STARTED ? STEP_ON : STEP_OVER);
}

/*
 * Reads on to the next line of a board that no whole report ended: true with the
 * line in t->said.  False where the command goes on otherwise, as *step says: it is
 * over, by a report of its result, by the firmware's failure at the program's
 * start or since another board says its name on the port that came back, or it is to
 * be begun again, since the time ended.
 */
static bool
next_line(talk_t *t, int64_t until, step_t *step)
{
	uint8_t byte;

	for (*step = STEP_ON; *step == STEP_ON;) {
		if (t->at == t->count) {
			*step = read_more(t, until);
			continue;
		}
		byte = t->bytes[t->at++];
		if (board_take(t->b, &t->reports, byte) ==
		    SMLM_SLOT_READING_WHOLE)
			*step = take_report(t);
		if (*step != STEP_ON ||
		    !board_lines_take(&t->lines, byte, &t->said))
			continue;
#ifndef SMLM_SERIAL_SEED_FAILURE_UNHEARD
		/* Seeded fault: without this, the same program is loaded again. */
		if (t->said.by_watchdog &&
		    t->said.number == SMLM_SLOT_NO_NUMBER && t->started) {
			*step = over(t, BOARD_BACK_IN_LOADER);
			continue;
		}
#endif
		if (t->said.names_board && t->unheard) {
			*step = confirm(t);
			if (*step != STEP_ON)
				continue;
			t->unheard = false;
		}
		return (true);
	}
	return (false);
}

/*
 * Waits for the loader's line of that kind, with that offset, or with kind 0
 * for a report of the result alone.  A report of the result ends the command
 * whatever is waited for.  A refusal, unless of a frame that an earlier try sent,
 * leads to another try, as the end of the time does.
 */
static step_t
wait_for(talk_t *t, smlm_slot_loader_line_t kind, uint32_t offset, int ms)
{
	const int64_t ends = board_now(t->b) + ms;
	const int64_t until = ends < t->until ? ends : t->until;
	const board_said_t *const said = &t->said;
	step_t step;

	while (next_line(t, until, &step)) {
		if (kind == SMLM_SLOT_LOADER_LINE_OPENING && t->b->out->watch &&
		    said->by_button)
			t->number = said->number;
#ifndef SMLM_SERIAL_SEED_ANY_NUMBER
		/* Seeded fault: without this, any loader's line is taken. */
		if (!is_ours(t, said->number))
			continue;
#endif
		if (said->kind == SMLM_SLOT_LOADER_LINE_REFUSES &&
		    kind != SMLM_SLOT_LOADER_LINE_OPENING) {
			t->b->out->end = BOARD_WRITE_FAILED;
			t->b->out->memory_failed =
			    said->rule == SMLM_SLOT_REFUSAL_MEMORY;
			return (STEP_AGAIN);
		}
		if (kind != 0 && said->kind == kind && said->offset == offset)
			return (STEP_ON);
	}
	return (step);
}

/*
 * Waits, where the port went away since the last try, until it is back and the
 * board on it has said who it is.  One that does not come back was unplugged.
 */
static step_t
wait_for_name(talk_t *t)
{
	const int64_t until = board_now(t->b) + SERIAL_LISTEN_MS + return_ms(t);
	step_t step = STEP_ON;

#ifdef SMLM_SERIAL_SEED_RETURNED_UNHEARD
	/* Seeded fault: a port that came back is written to without a word. */
	t->unheard = false;
#endif
	while ((t->b->port == -1 || t->unheard) && next_line(t, until, &step)) {
		/* The report of the command's result is read to its end. */
		if (t->said.kind == SMLM_SLOT_LOADER_LINE_RESULT &&
		    t->said.number == t->number)
			t->unheard = true;
	}
	return (step == STEP_AGAIN && t->b->port == -1 ?
	    over(t, BOARD_PORT_LOST) : step);
}

/*
 * Sends the line with the command's number.  A newline goes before a request:
 * it ends whatever part of a line the board still holds.
 */
static step_t
send(talk_t *t, smlm_loader_line_t line)
{
	const board_host_t *const host = t->b->host;
	board_outcome_t *const o = t->b->out;
	uint8_t bytes[1 + SMLM_SLOT_FRAME_LINE_BYTES];
	const bool request = line.kind == SMLM_SLOT_LOADER_LINE_REQUEST;
	size_t count = 0;

	line.number = t->number;
#ifndef SMLM_SERIAL_SEED_NO_NEWLINE
	if (request)
		bytes[count++] = '\n';
#endif
	count += smlm_loader_line_write(&line, bytes + count,
	    SMLM_SLOT_FRAME_LINE_BYTES);
	if (host->interrupted(host->context))
		return (over(t, BOARD_INTERRUPTED));
	/* From here on the slot may change, even if not every byte goes. */
	if (!request) {
		o->changed = true;
		o->memory_failed = false;
		/* These two end a load mode that takes them: a report is due. */
		o->end = line.kind == SMLM_SLOT_LOADER_LINE_END ||
		    line.kind == SMLM_SLOT_LOADER_LINE_CLEAR ? BOARD_SILENT :
		    BOARD_WRITE_FAILED;
	}
	o->in_loader = !o->changed;
	if (host->write_port(host->context, t->b->port, bytes, count)) {
		t->asked = true;
		return (STEP_ON);
	}
	if (!t->b->where.bridge->leaves || !t->asked)
		return (over(t, serial_board_lost(t->b)));
	/* The board was reset, and its port went with it. */
	serial_board_close(t->b);
	return (STEP_AGAIN);
}

/* Sends the line and waits for the answer that fits it. */
static step_t
ask(talk_t *t, smlm_loader_line_t line, smlm_slot_loader_line_t kind,
    uint32_t offset, int ms)
{
	const step_t step = send(t, line);

	return (step == STEP_ON ? wait_for(t, kind, offset, ms) : step);
}

/* Sends the image from begin to end, and waits for the result. */
static step_t
send_program(talk_t *t)
{
	const board_t *const b = t->b;
	const uint32_t size = (uint32_t)b->size;
	smlm_loader_line_t line = { .kind = SMLM_SLOT_LOADER_LINE_BEGIN,
	    .length = size };
	uint32_t sent = 0;
	step_t step;

	memcpy(line.digest, b->digest, sizeof(line.digest));
	step = ask(t, line, SMLM_SLOT_LOADER_LINE_EXPECTS, 0, answer_ms(t));
	while (step == STEP_ON && sent < size) {
		const uint32_t left = size - sent;
		const uint32_t count = left < SMLM_SLOT_DATA_BYTES ? left :
		    SMLM_SLOT_DATA_BYTES;

		line = (smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_DATA,
		    .offset = sent, .bytes = { b->image + sent, count } };
		sent += count;
		step = ask(t, line, SMLM_SLOT_LOADER_LINE_EXPECTS, sent,
		    answer_ms(t));
	}
	if (step != STEP_ON)
		return (step);
	t->started = true;
	t->watched = board_now(b) + WATCHDOG_MS + return_ms(t);
	return (ask(t, (smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_END },
	    (smlm_slot_loader_line_t)0, 0, RESULT_MS + return_ms(t)));
}

/* Has the board in its loader, by a request or by its button, and its opening line. */
static step_t
open_loader(talk_t *t)
{
	const int ms = OPENING_MS + return_ms(t);

#ifndef SMLM_SERIAL_SEED_WATCH_ASKED
	/* Seeded fault: without this, the watch is sent a request. */
	if (t->b->out->watch)
		return (wait_for(t, SMLM_SLOT_LOADER_LINE_OPENING, 0, ms));
#endif
	return (ask(t, (smlm_loader_line_t){ .kind =
	    SMLM_SLOT_LOADER_LINE_REQUEST }, SMLM_SLOT_LOADER_LINE_OPENING, 0, ms));
}

/*
 * One try, from the request on.  The opening line says once more who the board
 * is, under a check, before anything is changed.
 */
static step_t
try_once(talk_t *t)
{
	board_outcome_t *const o = t->b->out;
	step_t step;

	step = wait_for_name(t);
	if (step != STEP_ON)
		return (step);
	t->until = board_now(t->b) + TRY_MS + return_ms(t);
	step = open_loader(t);
	if (step != STEP_ON)
		return (step);
	step = confirm(t);
	if (step != STEP_ON)
		return (step);
	if (o->identity.format != SMLM_SLOT_FORMAT)
		return (over(t, BOARD_OTHER_FORMAT));
	if (t->b->image != NULL)
		return (send_program(t));
	return (ask(t, (smlm_loader_line_t){ .kind =
	    SMLM_SLOT_LOADER_LINE_CLEAR }, (smlm_slot_loader_line_t)0, 0,
	    RESULT_MS + return_ms(t)));
}

bool
serial_board_write(board_t *b)
{
	board_outcome_t *const o = b->out;
	talk_t talk = { .b = b };
	step_t step = STEP_AGAIN;

	if (o->identity.format != SMLM_SLOT_FORMAT)
		return (board_fail(b, BOARD_OTHER_FORMAT));
	if (b->image != NULL && b->size > o->capacity)
		return (board_fail(b, BOARD_TOO_LARGE));
	if (!o->watch) {
		talk.number = b->host->draw(b->host->context);
		if (talk.number == SMLM_SLOT_NO_NUMBER)
			return (board_fail(b, BOARD_NO_NUMBER));
	}
	b->host->found(b->host->context, &o->identity, o->loader_waits);
	board_lines_begin(&talk.lines);
	smlm_slot_reader_begin(&talk.reports);
	o->end = BOARD_NO_ANSWER;
	for (int i = 0; i < TRIES && step == STEP_AGAIN; i++)
		step = try_once(&talk);
	if (step == STEP_AGAIN && talk.started) {
		talk.until = talk.watched;
		(void)wait_for(&talk, (smlm_slot_loader_line_t)0, 0,
		    WATCHDOG_MS + return_ms(&talk));
	}
	return (o->end == BOARD_RUNS || o->end == BOARD_CLEARED);
}
