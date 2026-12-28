/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a program says, from its steps to a reader of the ready-made firmware's console:
 * a report with the text that the queue held, the lines between two reports, a console
 * that is opened anew within a line, one that loses bytes and one that takes none, and
 * what the reader is told that it lacks.  The programs are written by hand and the
 * engine runs them.
 */

#include <stdio.h>

#include "report.h"
#include "slot_report.h"
#include "speaking_programs.h"

enum {
	PAUSE = 500,
	REPEAT = 1000,
	SAID = 1 << 15,
	TEXTS = 256,
};

/* ---- a board that runs a program ------------------------------------------ */

static const smlm_ready_start_t start = {
	.slot = SMLM_SLOT_SLOT_STATE_PRESENT,
	.image = { .bytes = (const uint8_t *)"", .size = 1 },
};

typedef struct {
	host_t			h;
	uint32_t		spent;
	smlm_ready_report_t	report;
	char			bytes[SAID];	/* what the console sent */
	size_t			count;
} board_t;

static void
board_open(smlm_unit_t *unit, board_t *b, program_t *p, uint32_t repeat)
{
	const smlm_config_t config = { 0 };

	*b = (board_t){ .spent = 0 };
	host_open(unit, &b->h, p, TICK_HZ, 0);
	smlm_ready_report_begin(&b->report, SMLM_SLOT_IDENTITY_START
	    " 0.1 A board\n", &config, PAUSE, &start, b->h.e, SMLM_OK);
	smlm_ready_report_repeat(&b->report, repeat);
}

static void
run(smlm_unit_t *unit, board_t *b, uint64_t now)
{
	(void)run_out(unit, &b->h, now, GRANT, &b->spent);
}

/* The console takes at most room bytes; how many it took. */
static size_t
hear(board_t *b, uint64_t now, uint32_t opening, size_t room)
{
	size_t count, heard = 0;
	const char *bytes;

	while (heard < room && (bytes = smlm_ready_report_next(&b->report, now,
	    opening, &count)) != NULL) {
		if (count > room - heard)
			count = room - heard;
		if (count > sizeof(b->bytes) - b->count - 1)
			abort();
		memcpy(b->bytes + b->count, bytes, count);
		b->count += count;
		b->bytes[b->count] = '\0';
		heard += count;
		smlm_ready_report_took(&b->report, count);
	}
	return (heard);
}

/* ---- a reader of its console ---------------------------------------------- */

/*
 * What a computer makes of the bytes: how often each text was shown, how many it was
 * told of that did not arrive, the number that it expects, and the reports.
 */
typedef struct {
	uint32_t	shown[TEXTS];
	uint32_t	texts;
	uint32_t	wrong;		/* another text than the program said */
	uint64_t	lost;
	uint64_t	expected;
	uint32_t	again;
	uint32_t	whole;
	uint32_t	broken;
} listener_t;

/* Every program here says its text n so: length_of() letters from n on. */
static uint32_t
length_of(uint32_t n)
{
	return (n % 7 == 3 ? SHOWN + 8 : n * 13 % 47);
}

static bool
is_text(const smlm_slot_said_t *said)
{
	const uint32_t n = (uint32_t)said->number;
	uint32_t length = length_of(n);

	if (said->cut != (length > SHOWN))
		return (false);
	length = length > SHOWN ? SHOWN : length;
	if (said->slot != 0 || said->text.count != length)
		return (false);
	for (uint32_t i = 0; i < length; i++)
		if (said->text.untrusted[i] != letter(n % 20 + i))
			return (false);
	return (true);
}

static void
told(listener_t *l, const smlm_slot_said_t *said)
{
	if (said->number < l->expected) {
		l->again++;
		l->expected = 0;
	}
	l->lost += said->number - l->expected;
	l->expected = said->number;
	if (said->kind != SMLM_SLOT_LINE_KIND_TEXT)
		return;
	l->expected++;
	l->texts++;
	if (said->number < TEXTS)
		l->shown[said->number]++;
	l->wrong += is_text(said) ? 0 : 1;
}

static listener_t
listen_to(const char *bytes, size_t count)
{
	static smlm_slot_reader_t reader;
	listener_t l = { .texts = 0 };

	smlm_slot_reader_begin(&reader);
	for (size_t i = 0; i < count; i++) {
		switch (smlm_slot_reader_take(&reader, (uint8_t)bytes[i])) {
		case SMLM_SLOT_READING_SAID:
			told(&l, &reader.said);
			break;
		case SMLM_SLOT_READING_WHOLE:
			l.whole++;
			break;
		case SMLM_SLOT_READING_BROKEN:
		case SMLM_SLOT_READING_OTHER_FORMAT:
			l.broken++;
			break;
		case SMLM_SLOT_READING_MORE:
			break;
		}
	}
	return (l);
}

/* Whether each of the texts from from to to was shown once, and as it was said. */
static bool
shown_once(const listener_t *l, uint32_t from, uint32_t to)
{
	for (uint32_t n = from; n < to; n++)
		if (l->shown[n] != 1)
			return (false);
	return (l->wrong == 0 && l->again == 0);
}

/* ---- the programs --------------------------------------------------------- */

static void
say(program_t *p, uint32_t n)
{
	say_part(p, n % 20 * 8, length_of(n) * 8);
}

static void
begin_speaker(program_t *p, uint32_t ring)
{
	*p = (program_t){ .text_ring_bytes = ring };
	speaker(p);
	letters_in(p, 0, SHOWN + 30);
}

/* One that says count texts from the first on, then waits and says more of them. */
static void
twice(program_t *p, uint32_t ring, uint32_t count, uint32_t more)
{
	begin_speaker(p, ring);
	for (uint32_t n = 0; n < count; n++)
		say(p, n);
	wait_past(p, 100);
	for (uint32_t n = count; n < count + more; n++)
		say(p, n);
	wait_past(p, 1000000);
	smlm_op_ret(&p->code, 0, 1);
}

/* ---- the cases ------------------------------------------------------------ */

/*
 * A program that speaks and then faults: its last text stands above its fault, and the
 * count between them, in one whole report.
 */
static void
test_text_above_the_fault(smlm_unit_t *unit)
{
	static board_t b;
	const char *app, *text, *count, *fault;
	program_t p;
	listener_t l;

	begin_speaker(&p, MOST_RING);
	for (uint32_t n = 0; n < 3; n++)
		say(&p, n);
	word_in(&p, 10, 77);
	word_in(&p, 11, 0);
	smlm_op_divu(&p.code, 10, 11);
	smlm_op_ret(&p.code, 0, 1);
	board_open(unit, &b, &p, 0);
	run(unit, &b, 0);
	(void)hear(&b, 0, 1, SAID);
	l = listen_to(b.bytes, b.count);
	SMLM_CHECK(unit, l.whole == 1 && l.broken == 0 && l.lost == 0);
	SMLM_CHECK(unit, l.texts == 3 && shown_once(&l, 0, 3) &&
	    l.expected == 3);
	app = strstr(b.bytes, "\napp ");
	text = strstr(b.bytes, " 0000000000000002 00000000 =");
	count = strstr(b.bytes, " 0000000000000003\n");
	fault = strstr(b.bytes, "\nfaulted ");
	SMLM_CHECK(unit, app != NULL && text != NULL && count != NULL &&
	    fault != NULL && app < text && text < count && count < fault);
	/* All of it was told, so no more is said. */
	SMLM_CHECK(unit, hear(&b, 1, 1, SAID) == 0 &&
	    smlm_ready_report_wake(&b.report, 1) == SMLM_NEVER);
	host_close(&b.h);
}

/* A program that has said nothing yet has its count said, of zero. */
static void
test_nothing_yet(smlm_unit_t *unit)
{
	static board_t b;
	program_t p;
	listener_t l;

	begin_speaker(&p, MOST_RING);
	wait_past(&p, 100);
	say(&p, 0);
	wait_past(&p, 1000000);
	smlm_op_ret(&p.code, 0, 1);
	board_open(unit, &b, &p, 0);
	run(unit, &b, 0);
	(void)hear(&b, 0, 1, SAID);
	SMLM_CHECK(unit, strstr(b.bytes, "\ncount ") != NULL &&
	    strstr(b.bytes, " 0000000000000000\n") != NULL);
	run(unit, &b, 101);
	(void)hear(&b, 101, 1, SAID);
	l = listen_to(b.bytes, b.count);
	SMLM_CHECK(unit, l.whole == 1 && l.broken == 0 && l.lost == 0 &&
	    l.texts == 1 && shown_once(&l, 0, 1));
	host_close(&b.h);
}

/*
 * A queue that is too small: what it refused is told once, in a report and between two,
 * also where no text follows; the texts shown and lost are all that was said.
 */
static void
test_losses(smlm_unit_t *unit)
{
	static board_t b;

	for (uint32_t count = 0; count < 12; count++)
		for (uint32_t more = 0; more < 12; more++) {
			program_t p;
			listener_t l;

			twice(&p, LEAST_RING, count, more);
			board_open(unit, &b, &p, 0);
			run(unit, &b, 0);
			(void)hear(&b, 0, 1, SAID);
			l = listen_to(b.bytes, b.count);
			SMLM_CHECK(unit, l.texts + l.lost == count);
			run(unit, &b, 101);
			(void)hear(&b, 101, 1, SAID);
			l = listen_to(b.bytes, b.count);
			SMLM_CHECK(unit, l.texts + l.lost == count + more &&
			    l.expected == count + more);
			SMLM_CHECK(unit, l.wrong == 0 && l.again == 0 &&
			    l.broken == 0 && l.whole == 1);
			SMLM_CHECK(unit, count + more < 12 || l.lost > 0);
			host_close(&b.h);
		}
}

/*
 * The console is opened anew at every byte of two texts' lines: what the first opening
 * had of a line is followed by a report, which has the text again unless all of its line
 * but the newline had gone out.
 */
static void
test_opened_within_a_line(smlm_unit_t *unit)
{
	static board_t b;
	size_t lines = 1;

	for (size_t cut = 0; cut < lines; cut++) {
		program_t p;
		listener_t l;
		size_t before;

		twice(&p, MOST_RING, 1, 2);
		board_open(unit, &b, &p, 0);
		run(unit, &b, 0);
		(void)hear(&b, 0, 1, SAID);
		run(unit, &b, 101);
		if (cut == 0) {
			before = b.count;
			(void)hear(&b, 101, 1, SAID);
			lines = b.count - before;
			b.count = before;
			host_close(&b.h);
			continue;
		}
		SMLM_CHECK(unit, hear(&b, 101, 1, cut) == cut);
		(void)hear(&b, 102, 2, SAID);
		l = listen_to(b.bytes, b.count);
		SMLM_CHECK(unit, l.lost == 0 && l.texts == 3 &&
		    shown_once(&l, 0, 3));
		SMLM_CHECK(unit, l.whole == 2 && l.broken == 0);
		/* Nothing goes out while it is closed, and nothing wakes the board. */
		SMLM_CHECK(unit, hear(&b, 103, 0, SAID) == 0 &&
		    smlm_ready_report_wake(&b.report, 103) == SMLM_NEVER);
		host_close(&b.h);
	}
	SMLM_CHECK(unit, lines > 100);
}

/*
 * A wire that loses every run of the bytes of two texts' lines: each text is shown once,
 * as it was said, or is told of as one that did not arrive.
 */
static void
test_lost_bytes(smlm_unit_t *unit)
{
	static board_t b;
	static char heard[SAID];
	program_t p;
	listener_t l;
	size_t from, to;

	twice(&p, MOST_RING, 1, 2);
	board_open(unit, &b, &p, 0);
	run(unit, &b, 0);
	(void)hear(&b, 0, 1, SAID);
	from = b.count;
	run(unit, &b, 101);
	(void)hear(&b, 101, 1, SAID);
	to = b.count;
	(void)hear(&b, 102, 2, SAID);
	for (size_t at = from; at < to; at++)
		for (size_t end = at; end <= to; end++) {
			memcpy(heard, b.bytes, at);
			memcpy(heard + at, b.bytes + end, b.count - end);
			l = listen_to(heard, at + b.count - end);
			SMLM_CHECK(unit, l.wrong == 0 && l.again == 0 &&
			    l.shown[0] == 1 && l.shown[1] <= 1 &&
			    l.shown[2] <= 1);
			SMLM_CHECK(unit, l.texts + l.lost == 3 &&
			    l.expected == 3);
		}
	host_close(&b.h);
}

/* One that says a text, or a few, at each waking, for good. */
static void
endless(program_t *p, uint32_t ring)
{
	smlm_label_t again;

	begin_speaker(p, ring);
	again = smlm_asm_here(&p->code);
	for (uint32_t n = 0; n < 28; n++) {
		if (n % 4 == 0)
			wait_past(p, 10);
		say(p, n);
	}
	smlm_op_jmp(&p->code, again);
	smlm_op_ret(&p->code, 0, 1);
}

/*
 * A program that says more than a slow line carries, on a console that says its report
 * again: each report ends, though it takes longer than the time between two, and that
 * time counts from its end; and no line is cut.
 */
static void
test_without_end(smlm_unit_t *unit)
{
	enum { LINE_TICKS = 100, UNTIL = 60000 };
	static board_t b;
	uint64_t ended = 0, longest = 0, began = 0;
	program_t p;
	listener_t l;

	endless(&p, MOST_RING);
	board_open(unit, &b, &p, REPEAT);
	for (uint64_t now = 0; now < UNTIL; now += LINE_TICKS) {
		const char *bytes;
		size_t count;

		run(unit, &b, now);
		bytes = smlm_ready_report_next(&b.report, now, 1, &count);
		if (bytes == NULL)
			continue;
		if (bytes[0] == '\n') {
			SMLM_CHECK(unit, now == 0 ||
			    now - ended >= REPEAT);
			SMLM_CHECK(unit, now == 0 ||
			    now - ended <= REPEAT + 2 * LINE_TICKS);
			began = now;
		}
		(void)hear(&b, now, 1, count);
		if (strncmp(b.bytes + b.count - 4, "end\n", 4) == 0) {
			ended = now;
			if (now - began > longest)
				longest = now - began;
		}
	}
	l = listen_to(b.bytes, b.count);
	SMLM_CHECK(unit, longest > REPEAT);
	SMLM_CHECK(unit, l.whole >= 10);
	SMLM_CHECK(unit, l.broken == 0 && l.again == 0 && l.lost > 0);
	host_close(&b.h);
}

/*
 * A console that never has room: each pass offers the same bytes and asks to be back
 * before long, and the program runs on.
 */
static void
test_no_room(smlm_unit_t *unit)
{
	static board_t b;
	const char *first = NULL;
	smlm_text_item_t item;
	program_t p;

	endless(&p, LEAST_RING);
	board_open(unit, &b, &p, REPEAT);
	for (uint64_t now = 0; now < 5000; now += 10) {
		size_t count = 0;
		const char *bytes;

		run(unit, &b, now);
		bytes = smlm_ready_report_next(&b.report, now, 1, &count);
		if (first == NULL)
			first = bytes;
		SMLM_CHECK(unit, bytes == first && count > 0);
		SMLM_CHECK(unit, smlm_ready_report_wake(&b.report, now) > now &&
		    smlm_ready_report_wake(&b.report, now) < now + PAUSE);
	}
	SMLM_CHECK(unit, smlm_text_next(b.h.e, (smlm_app_id_t){ .number = 1 },
	    &item) && item.said > 100 && item.number == 0);
	host_close(&b.h);
}

/* A program that says nothing has no line for it, and its report comes again. */
static void
test_silent(smlm_unit_t *unit)
{
	static board_t b;
	program_t p = { .code.size = 0 };
	listener_t l;

	function(&p, SLOTS, WORD, 32);
	p.classes[p.class_count - 1].stack_bytes = SLOTS * 4;
	p.classes[p.class_count - 1].heap_space_bytes = 1024;
	wait_past(&p, 1000000);
	smlm_op_ret(&p.code, 0, 1);
	board_open(unit, &b, &p, REPEAT);
	run(unit, &b, 0);
	(void)hear(&b, 7, 1, SAID);
	SMLM_CHECK(unit, strstr(b.bytes, "count ") == NULL &&
	    strstr(b.bytes, "text ") == NULL);
	SMLM_CHECK(unit, smlm_ready_report_wake(&b.report, 8) == 7 + REPEAT);
	SMLM_CHECK(unit, hear(&b, 6 + REPEAT, 1, SAID) == 0);
	SMLM_CHECK(unit, hear(&b, 7 + REPEAT, 1, SAID) > 0);
	l = listen_to(b.bytes, b.count);
	SMLM_CHECK(unit, l.whole == 2 && l.broken == 0 && l.texts == 0 &&
	    l.expected == 0);
	host_close(&b.h);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_text_above_the_fault),
	SMLM_UNIT_CASE(test_nothing_yet),
	SMLM_UNIT_CASE(test_losses),
	SMLM_UNIT_CASE(test_opened_within_a_line),
	SMLM_UNIT_CASE(test_lost_bytes),
	SMLM_UNIT_CASE(test_without_end),
	SMLM_UNIT_CASE(test_no_room),
	SMLM_UNIT_CASE(test_silent),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
