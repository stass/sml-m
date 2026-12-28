/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the processes of an app say: the records that the host is shown, their
 * numbers and their cuts; a queue without room; that a program runs the same
 * whatever the host takes; and what a text costs a program, and a silent one.
 * The queue and the ring are compiled here, with a count of what they copy.
 */

#include <string.h>

#include "container.h"
#include "load.h"
#include "smlm_image.h"
#include "timed_programs.h"

static uint32_t copied;

static void
counted_copy(void *to, const void *from, size_t bytes)
{
	copied += (uint32_t)bytes;
	memcpy(to, from, bytes);
}

#define	__builtin_memcpy	counted_copy
#include "mailbox.c"
#include "text_queue.c"
#undef __builtin_memcpy

#ifdef SMLM_TIMERS_COUNTED
smlm_timers_work_t smlm_timers_work;
#endif

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))
#define	SHOWN		SMLM_TEXT_SHOWN_BYTES
#define	KEPT		SMLM_ISA_TEXT_KEPT_BYTES
#define	LEAST_RING	SMLM_IMAGE_LEAST_TEXT_RING_BYTES
#define	MOST_RING	SMLM_IMAGE_GREATEST_TEXT_RING_BYTES

/* A program's frame: its strings from slot 0 on, three slots each. */
#define	SLOTS		20u
#define	STRING(n)	(3 * (n))
#define	VIA		18u
/* Of the view that a program says from. */
#define	VIEW		15u

static const smlm_app_id_t app = { .number = 1 };
static const uint32_t grants[] = { GRANT, 1, 7, 64 };

/* Byte i of the text that the programs say parts of: printable, none like its
 * neighbors. */
static uint8_t
letter(uint32_t i)
{
	return ((uint8_t)('!' + i * 7 % 90));
}

static void
speaker(program_t *p)
{
	function(p, SLOTS, WORD, 32);
	p->classes[p->class_count - 1].stack_bytes = SLOTS * 4;
	p->classes[p->class_count - 1].heap_space_bytes = 1024;
	if (p->text_ring_bytes == 0)
		p->text_ring_bytes = MOST_RING;
}

/* Slot a becomes value, in one instruction where that does. */
static void
figure_in(program_t *p, uint32_t a, uint32_t value)
{
	if (value <= INT16_MAX)
		smlm_op_li(&p->code, a, value);
	else
		word_in(p, a, value);
}

/* The three slots from a become a view of all of a string of bytes bytes at text. */
static void
string_in(program_t *p, uint32_t a, const uint8_t *text, uint32_t bytes)
{
	uint32_t i, word = 0;

	figure_in(p, a, bytes * 8);
	smlm_op_build(&p->code, a, 0);
	for (i = 0; bytes - i >= 4; i += 4) {
		for (uint32_t b = 0; b < 4; b++)
			word = word << 8 | text[i + b];
		word_in(p, VIA, word);
		smlm_op_put(&p->code, VIA, 31);
	}
	for (; i < bytes; i++) {
		figure_in(p, VIA, text[i]);
		smlm_op_put(&p->code, VIA, 7);
	}
	smlm_op_seal(&p->code, a);
}

static void
letters_in(program_t *p, uint32_t a, uint32_t bytes)
{
	uint8_t text[2 * SHOWN];

	for (uint32_t i = 0; i < bytes; i++)
		text[i] = letter(i);
	string_in(p, a, text, bytes);
}

/* Says the bits bits from offset of the string at slot 0. */
static void
say_part(program_t *p, uint32_t offset, uint32_t bits)
{
	smlm_op_mov(&p->code, VIEW, 0);
	figure_in(p, VIEW + 1, offset);
	figure_in(p, VIEW + 2, bits);
	smlm_op_log(&p->code, VIEW);
}

static uint8_t
byte_of(const smlm_text_item_t *item, uint32_t i)
{
	return (i < item->first_bytes ? item->first[i] :
	    item->second[i - item->first_bytes]);
}

static uint32_t
bytes_of(const smlm_text_item_t *item)
{
	return (item->first_bytes + item->second_bytes);
}

/* Whether item is the letters from from on, bytes of them. */
static bool
is_letters(const smlm_text_item_t *item, uint32_t from, uint32_t bytes)
{
	if (bytes_of(item) != bytes)
		return (false);
	for (uint32_t i = 0; i < bytes; i++)
		if (byte_of(item, i) != letter(from + i))
			return (false);
	return (true);
}

/*
 * Two processes, the first of which says texts of every kind of length and the
 * second one of its own: each record is whole, under its speaker, in the order in
 * which it was said, and numbered without a gap.
 */
static void
test_records(smlm_unit_t *unit)
{
	static const struct {
		uint32_t bytes, shown;
	} said[] = { { 3, 3 }, { 0, 0 }, { SHOWN, SHOWN },
	    { SHOWN + 1, SHOWN }, { SHOWN + 20, SHOWN } };

	for (size_t g = 0; g < COUNT(grants); g++) {
		program_t p = { .code.size = 0 };
		uint32_t next[2] = { 0, 0 }, spent = 0;
		smlm_text_item_t item;
		host_t h;

		speaker(&p);
		letters_in(&p, 0, SHOWN + 20);
		for (uint32_t i = 0; i < COUNT(said); i++)
			say_part(&p, 0, said[i].bytes * 8);
		smlm_op_ret(&p.code, 0, 1);
		speaker(&p);
		string_in(&p, 0, (const uint8_t *)"me", 2);
		smlm_op_log(&p.code, 0);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
		    item.kind == SMLM_TEXT_NOTHING && item.said == 0);
		(void)run_out(unit, &h, 0, grants[g], &spent);
		SMLM_CHECK(unit, returned(&h, 0) && returned(&h, 1));
		for (uint64_t n = 0; n < COUNT(said) + 1; n++) {
			SMLM_CHECK(unit, smlm_text_next(h.e, app, &item));
			SMLM_CHECK_EQ(unit, item.kind, SMLM_TEXT_RECORD);
			SMLM_CHECK(unit, item.number == n &&
			    item.said == COUNT(said) + 1);
			SMLM_CHECK(unit, item.process < 2);
			if (item.process == 1) {
				SMLM_CHECK(unit, next[1]++ == 0 &&
				    bytes_of(&item) == 2 &&
				    byte_of(&item, 0) == 'm' &&
				    byte_of(&item, 1) == 'e' && !item.cut);
			} else {
				SMLM_CHECK(unit, next[0] < COUNT(said) &&
				    is_letters(&item, 0, said[next[0]].shown));
				SMLM_CHECK_EQ(unit, item.cut,
				    said[next[0]].bytes > SHOWN);
				next[0]++;
			}
			SMLM_CHECK(unit, smlm_text_release(h.e, app, n + 1));
		}
		SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
		    item.kind == SMLM_TEXT_NOTHING);
		host_close(&h);
	}
}

/*
 * Where a longer text is cut: behind the last whole character within the bound,
 * whose bytes may lie on both sides of it, and three bytes back where what stands
 * there is no character.
 */
static void
test_cut(smlm_unit_t *unit)
{
	static const struct {
		const char *end;	/* of a text that lead letters begin */
		uint32_t lead, shown;
		bool cut;
	} cases[] = {
		{ "\xC3\xA9z", SHOWN - 1, SHOWN - 1, true },
		{ "\xC3\xA9z", SHOWN - 2, SHOWN, true },
		{ "\xC3\xA9", SHOWN - 2, SHOWN, false },
		{ "\xE2\x82\xAC", SHOWN - 2, SHOWN - 2, true },
		{ "\xE2\x82\xAC", SHOWN - 1, SHOWN - 1, true },
		{ "\xE2\x82\xACz", SHOWN - 3, SHOWN, true },
		{ "\xF0\x9F\x98\x80", SHOWN - 3, SHOWN - 3, true },
		{ "\xF0\x9F\x98\x80", SHOWN - 2, SHOWN - 2, true },
		{ "\xF0\x9F\x98\x80", SHOWN - 1, SHOWN - 1, true },
		{ "\xF0\x9F\x98\x80z", SHOWN - 4, SHOWN, true },
		{ "\x80\x80\x80\x80\x80\x80", SHOWN - 5, SHOWN - 3, true },
	};

	for (size_t c = 0; c < COUNT(cases); c++) {
		const uint32_t bytes = cases[c].lead +
		    (uint32_t)strlen(cases[c].end);
		uint8_t text[2 * SHOWN];
		program_t p = { .code.size = 0 };
		smlm_text_item_t item;
		uint32_t spent = 0;
		host_t h;

		for (uint32_t i = 0; i < cases[c].lead; i++)
			text[i] = letter(i);
		memcpy(text + cases[c].lead, cases[c].end,
		    bytes - cases[c].lead);
		speaker(&p);
		string_in(&p, 0, text, bytes);
		smlm_op_log(&p.code, 0);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
		    item.kind == SMLM_TEXT_RECORD);
		SMLM_CHECK_EQ(unit, bytes_of(&item), cases[c].shown);
		SMLM_CHECK_EQ(unit, item.cut, cases[c].cut);
		for (uint32_t i = 0; i < cases[c].shown; i++)
			SMLM_CHECK_EQ(unit, byte_of(&item, i), text[i]);
		host_close(&h);
	}
}

/* ------------------------------------------- a queue of one long record */

#define	SAYS	40u

/* The part of the letters that a talker says as its record numbered n. */
static uint32_t
from_of(uint32_t n)
{
	return (n * 5 % 23);
}

static uint32_t
length_of(uint32_t n)
{
	return (n % 7 == 3 ? SHOWN + 8 : n * 13 % 47);
}

/* A process that says SAYS parts of the letters into a ring of ring bytes. */
static void
talker(program_t *p, uint32_t ring)
{
	p->text_ring_bytes = ring;
	speaker(p);
	letters_in(p, 0, SHOWN + 30);
	for (uint32_t n = 0; n < SAYS; n++)
		say_part(p, from_of(n) * 8, length_of(n) * 8);
	smlm_op_ret(&p->code, 0, 1);
}

/* What a host was told, by the numbers alone. */
typedef struct {
	uint64_t	told;		/* of the records numbered below it */
	uint32_t	records;
	uint32_t	refused;	/* said to be missing */
	uint32_t	counts;		/* the bare ones */
} told_t;

/* Takes one item, and says whether there was one. */
static bool
take_item(smlm_unit_t *unit, host_t *h, told_t *t)
{
	smlm_text_item_t item = { .said = 0 };
	uint32_t n, shown;

	if (!smlm_text_next(h->e, app, &item))
		smlm_unit_fail(unit, __FILE__, __LINE__, "no queue");
	if (item.kind == SMLM_TEXT_NOTHING) {
		if (item.said != t->told)
			smlm_unit_fail(unit, __FILE__, __LINE__, "unsaid loss");
		return (false);
	}
	if (item.kind == SMLM_TEXT_COUNT) {
		if (item.said <= t->told)
			smlm_unit_fail(unit, __FILE__, __LINE__, "count");
		t->refused += (uint32_t)(item.said - t->told);
		t->counts++;
		t->told = item.said;
	} else {
		n = (uint32_t)item.number;
		shown = length_of(n) > SHOWN ? SHOWN : length_of(n);
		if (n < t->told || item.said <= n ||
		    !is_letters(&item, from_of(n), shown) ||
		    item.cut != (length_of(n) > SHOWN))
			smlm_unit_fail(unit, __FILE__, __LINE__, "record");
		t->refused += n - (uint32_t)t->told;
		t->records++;
		t->told = n + 1u;
	}
	if (!smlm_text_release(h->e, app, t->told))
		smlm_unit_fail(unit, __FILE__, __LINE__, "release");
	return (true);
}

/* When a host takes: never, all there is behind each run, or an item now and
 * then. */
typedef enum {
	NEVER,
	ALWAYS,
	NOW_AND_THEN,
	HOSTS,
} taking_t;

static void
take_as(smlm_unit_t *unit, host_t *h, taking_t taking, uint32_t run, told_t *t)
{
	if (taking == NOW_AND_THEN && run % 11 == 5)
		(void)take_item(unit, h, t);
	while (taking == ALWAYS && take_item(unit, h, t))
		continue;
}

/*
 * A program that says more than its queue holds, under hosts that take always,
 * never and now and then: each run ends the same with the same fuel and the
 * program ends the same, the numbers and the bare count account for every call,
 * and a loss at the end is told of.
 */
static void
test_same_run(smlm_unit_t *unit)
{
	enum { RUNS = 1 << 14 };
	static smlm_result_t first[RUNS];
	static const uint32_t rings[] = { LEAST_RING, 2 * LEAST_RING, MOST_RING };

	for (size_t g = 1; g < COUNT(grants); g++)
		for (size_t s = 0; s < COUNT(rings); s++)
			for (taking_t taking = NEVER; taking < HOSTS; taking++) {
				program_t p = { .code.size = 0 };
				told_t told = { .told = 0 };
				uint32_t run = 0, frame[SLOTS];
				smlm_result_t r = { .needed = 0 };
				host_t h;

				talker(&p, rings[s]);
				host_open(unit, &h, &p, TICK_HZ, 0);
				do {
					SMLM_CHECK(unit, run < RUNS);
					r = smlm_run(h.e, r.needed > grants[g] ?
					    r.needed : grants[g], SMLM_NEVER);
					if (taking == NEVER)
						first[run] = r;
					SMLM_CHECK(unit, r.reason ==
					    first[run].reason && r.spent ==
					    first[run].spent && r.needed ==
					    first[run].needed && r.wake ==
					    first[run].wake);
					take_as(unit, &h, taking, run++, &told);
				} while (r.reason == SMLM_RUN_GRANT);
				SMLM_CHECK_EQ(unit, r.reason, SMLM_RUN_IDLE);
				SMLM_CHECK(unit, returned(&h, 0));
				memcpy(frame, frame_of(&h, 0), sizeof(frame));
				SMLM_CHECK_EQ(unit, frame[VIEW + 2],
				    length_of(SAYS - 1) * 8);
				while (take_item(unit, &h, &told))
					continue;
				SMLM_CHECK_EQ(unit, told.records + told.refused,
				    SAYS);
				SMLM_CHECK(unit, told.told == SAYS);
				SMLM_CHECK(unit, told.records != 0);
				if (taking == NEVER)
					SMLM_CHECK(unit, told.refused != 0 &&
					    told.counts == 1);
				if (taking == ALWAYS && grants[g] < 64)
					SMLM_CHECK_EQ(unit, told.refused, 0);
				host_close(&h);
			}
}

/*
 * A view that its owner does not hold faults the process and says nothing, with
 * the queue empty and full; one of no bits asks nothing of its owner; and one that
 * is not of whole bytes says those that its rounded figures give.
 */
static void
test_views(smlm_unit_t *unit)
{
	static const struct {
		bool owned, held;
		uint32_t offset, bits, from, bytes;
	} cases[] = {
		{ true, true, 0, 64, 0, 8 }, { true, false, 0, 65, 0, 0 },
		{ true, false, 64, 1, 0, 0 }, { true, false, 8, 64, 0, 0 },
		{ true, false, UINT32_MAX, 8, 0, 0 },
		{ true, false, 8, UINT32_MAX, 0, 0 },
		{ true, true, UINT32_MAX, 0, 0, 0 },
		{ true, true, 64, 0, 0, 0 }, { true, true, 12, 20, 1, 2 },
		{ true, true, 63, 1, 7, 0 }, { true, true, 60, 4, 7, 0 },
		{ false, false, 0, 8, 0, 0 }, { false, true, 0, 0, 0, 0 },
	};

	for (size_t c = 0; c < COUNT(cases); c++)
		for (uint32_t full = 0; full <= 1; full++) {
			program_t p = { .code.size = 0 };
			uint32_t spent = 0;
			smlm_text_item_t item;
			host_t h;

			p.text_ring_bytes = LEAST_RING;
			speaker(&p);
			if (full) {
				letters_in(&p, STRING(1), KEPT);
				smlm_op_log(&p.code, STRING(1));
			}
			letters_in(&p, 0, 8);
			if (!cases[c].owned)
				word_in(&p, 0, 0);
			say_part(&p, cases[c].offset, cases[c].bits);
			smlm_op_ret(&p.code, 0, 1);
			host_open(unit, &h, &p, TICK_HZ, 0);
			(void)run_out(unit, &h, 0, GRANT, &spent);
			if (cases[c].held)
				SMLM_CHECK(unit, returned(&h, 0));
			else
				SMLM_CHECK(unit, faulted(&h, 0,
				    SMLM_ISA_FAULT_BOUNDS));
			SMLM_CHECK(unit, smlm_text_next(h.e, app, &item));
			SMLM_CHECK(unit, item.said ==
			    full + cases[c].held);
			if (!full && cases[c].held)
				SMLM_CHECK(unit, item.kind ==
				    SMLM_TEXT_RECORD && is_letters(&item,
				    cases[c].from, cases[c].bytes));
			host_close(&h);
		}
}

/*
 * A host releases what it was shown and no more: a count that lies past the item
 * or behind an earlier one changes nothing, and one that says less than was said
 * since leaves the rest to be told.  The mark stays with every item.
 */
static void
test_release(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	smlm_text_item_t item, again;
	uint32_t spent = 0;
	host_t h;

	p.text_ring_bytes = LEAST_RING;
	speaker(&p);
	letters_in(&p, 0, KEPT);
	/* Two that are kept, two that are not; and then, one and one. */
	say_part(&p, 0, 8);
	say_part(&p, 8, 8);
	say_part(&p, 0, KEPT * 8);
	say_part(&p, 0, KEPT * 8);
	sleep_past(&p, 100);
	letters_in(&p, 0, KEPT);
	say_part(&p, 0, KEPT * 8);
	say_part(&p, 0, KEPT * 8);
	smlm_op_ret(&p.code, 0, 1);
	host_open(unit, &h, &p, TICK_HZ, 0);
	SMLM_CHECK(unit, !smlm_text_release(h.e, app, 1));
	SMLM_CHECK(unit, smlm_text_release(h.e, app, 0));
	(void)run_out(unit, &h, 0, GRANT, &spent);
	smlm_text_mark(h.e, app);
	SMLM_CHECK(unit, !smlm_text_release(h.e, app, 2));
	SMLM_CHECK(unit, !smlm_text_release(h.e, app, 4));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) && item.number == 0 &&
	    item.said == 4 && item.marked == 4);
	SMLM_CHECK(unit, smlm_text_release(h.e, app, 0));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &again) && again.number == 0);
	SMLM_CHECK(unit, smlm_text_release(h.e, app, 1));
	SMLM_CHECK(unit, !smlm_text_release(h.e, app, 0));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) && item.number == 1 &&
	    is_letters(&item, 1, 1));
	SMLM_CHECK(unit, smlm_text_release(h.e, app, 2));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
	    item.kind == SMLM_TEXT_COUNT && item.said == 4);
	/* The program says more before the host is done with the count. */
	(void)run_out(unit, &h, 101, GRANT, &spent);
	SMLM_CHECK(unit, smlm_text_release(h.e, app, item.said));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
	    item.kind == SMLM_TEXT_RECORD && item.number == 4 &&
	    item.said == 6 && item.marked == 4);
	SMLM_CHECK(unit, smlm_text_release(h.e, app, 5));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
	    item.kind == SMLM_TEXT_COUNT && item.said == 6);
	SMLM_CHECK(unit, !smlm_text_release(h.e, app, 7));
	SMLM_CHECK(unit, smlm_text_release(h.e, app, 6));
	SMLM_CHECK(unit, smlm_text_next(h.e, app, &item) &&
	    item.kind == SMLM_TEXT_NOTHING);
	host_close(&h);
}

/*
 * The queue is the app's: what a process said before a fault is there behind it,
 * and the numbers go on through its restarts and the app's.
 */
static void
test_restarts(smlm_unit_t *unit)
{
	static const uint8_t policies[] = { SMLM_IMAGE_FAULT_POLICY_RESTART,
	    SMLM_IMAGE_FAULT_POLICY_RESTART_APP };

	for (size_t i = 0; i < COUNT(policies); i++) {
		program_t p = { .code.size = 0 };
		smlm_text_item_t item;
		uint64_t n;
		host_t h;

		speaker(&p);
		letters_in(&p, 0, 4);
		smlm_op_log(&p.code, 0);
		say_part(&p, 0, 64);
		smlm_op_ret(&p.code, 0, 1);
		p.restarts[0] = (smlm_restart_t){ .class_index = 0,
		    .on_fault = policies[i],
		    .on_exit = SMLM_IMAGE_EXIT_POLICY_STOP, .limit = 3,
		    .window_ms = 100000 };
		p.restart_count = 1;
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_through(unit, &h, 0, 0, GRANT);
		SMLM_CHECK(unit, faulted(&h, 0, SMLM_ISA_FAULT_BOUNDS));
		for (n = 0; smlm_text_next(h.e, app, &item) &&
		    item.kind == SMLM_TEXT_RECORD; n++)
			SMLM_CHECK(unit, item.number == n && is_letters(&item, 0, 4) &&
			    smlm_text_release(h.e, app, n + 1));
		SMLM_CHECK(unit, n == 4);
		host_close(&h);
	}
}

/* Each app has its own queue, and one that says nothing, or is not there, none. */
static void
test_apps(smlm_unit_t *unit)
{
	const smlm_app_id_t others[] = { { .number = 0 }, { .number = 2 },
	    { .number = 4 }, { .number = UINT32_MAX } };
	program_t p[3] = { { .code.size = 0 } };
	smlm_text_item_t item = { .number = 77 };
	uint32_t spent = 0;
	bool loaded;
	host_t h;

	for (uint32_t a = 0; a < COUNT(p); a++) {
		speaker(&p[a]);
		letters_in(&p[a], 0, a + 1);
		if (a != 1)
			smlm_op_log(&p[a].code, 0);
		else
			p[a].text_ring_bytes = 0;
		smlm_op_ret(&p[a].code, 0, 1);
	}
	hosts_load(unit, &h, p, COUNT(p), TICK_HZ, (smlm_config_t){ .apps = 0 },
	    &loaded);
	SMLM_CHECK(unit, loaded && smlm_start(h.e) == SMLM_OK);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	for (uint32_t i = 0; i < COUNT(others); i++) {
		SMLM_CHECK(unit, !smlm_text_next(h.e, others[i], &item) &&
		    item.number == 77 && !smlm_text_release(h.e, others[i], 0));
		smlm_text_mark(h.e, others[i]);
	}
	for (uint32_t a = 0; a < COUNT(p); a += 2)
		SMLM_CHECK(unit, smlm_text_next(h.e, (smlm_app_id_t){
		    .number = a + 1 }, &item) && item.number == 0 &&
		    item.said == 1 && is_letters(&item, 0, a + 1));
	host_close(&h);
}

/* What a load of p asks of the arena's NORMAL memory, and how it goes. */
static smlm_err
demand_of(smlm_unit_t *unit, program_t *p, size_t *normal)
{
	uint8_t image[IMAGE_MAX];
	const size_t size = image_of(p, image);
	smlm_container_t container;
	smlm_sections_t sections;
	smlm_demand_t demand = { .normal = 0 };
	smlm_err status;

	if (smlm_container_read(image, size, &container) !=
	    SMLM_CONTAINER_ACCEPTED) {
		smlm_unit_fail(unit, __FILE__, __LINE__, "container");
		return (SMLM_ERR_IMAGE);
	}
	sections = smlm_image_sections(&container);
	status = smlm_load_demand(&sections, &demand);
	*normal = demand.normal;
	return (status);
}

/*
 * A record has 16 bits for its speaker: an app of more slots than they name is
 * refused where it has a queue, and only there.
 */
static void
test_speakers(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	size_t normal;

	speaker(&p);
	smlm_op_ret(&p.code, 0, 1);
	speaker(&p);
	smlm_op_ret(&p.code, 0, 1);
	p.classes[0].start = p.classes[0].slots = UINT16_MAX;
	SMLM_CHECK_EQ(unit, demand_of(unit, &p, &normal), SMLM_OK);
	p.classes[1].start = p.classes[1].slots = 2;
	SMLM_CHECK_EQ(unit, demand_of(unit, &p, &normal), SMLM_ERR_MEMORY);
	p.text_ring_bytes = 0;
	SMLM_CHECK_EQ(unit, demand_of(unit, &p, &normal), SMLM_OK);
}

/*
 * A program that says something pays for the queue's ring and its own words, and
 * one that says nothing for neither.
 */
static void
test_silent(smlm_unit_t *unit)
{
	static const uint32_t rings[] = { 120, 256, MOST_RING };
	const size_t words = 3 * sizeof(uint64_t) + sizeof(uint32_t *) +
	    5 * sizeof(uint32_t) + (sizeof(uint32_t *) == 8 ? 4 : 0);
	program_t p = { .code.size = 0 };
	size_t silent = 0, speaking = 0;

	speaker(&p);
	smlm_op_ret(&p.code, 0, 1);
	p.text_ring_bytes = 0;
	SMLM_CHECK_EQ(unit, demand_of(unit, &p, &silent), SMLM_OK);
	for (size_t i = 0; i < COUNT(rings); i++) {
		p.text_ring_bytes = rings[i];
		SMLM_CHECK_EQ(unit, demand_of(unit, &p, &speaking), SMLM_OK);
		SMLM_CHECK(unit, speaking - silent == rings[i] + words);
	}
}

/* Waits until the clock has gone past us microseconds from now. */
static void
wait_past(program_t *p, uint64_t us)
{
	pair_in(p, STRING(2), us);
	smlm_op_due(&p->code, STRING(2), STRING(2));
	smlm_op_sleep(&p->code, STRING(2));
}

/*
 * The queue copies the bytes that a record keeps once, and nothing of a text that
 * it has no room for; and the step takes no word of the process's heap.
 */
static void
test_costs(smlm_unit_t *unit)
{
	static const struct {
		uint32_t bytes, copied;
	} texts[] = { { 0, 0 }, { 1, 1 }, { 60, 60 }, { SHOWN, SHOWN },
	    { KEPT, KEPT }, { KEPT + 7, KEPT } };

	for (size_t t = 0; t < COUNT(texts); t++)
		for (uint32_t full = 0; full <= 1; full++) {
			program_t p = { .code.size = 0 };
			uint32_t spent = 0, before, frontier;
			const smlm_objects_t *objects;
			host_t h;

			p.text_ring_bytes = LEAST_RING;
			speaker(&p);
			letters_in(&p, STRING(1), KEPT + 7);
			smlm_op_mov(&p.code, 0, STRING(1));
			if (full)
				say_part(&p, 0, KEPT * 8);
			wait_past(&p, 100);
			say_part(&p, 0, texts[t].bytes * 8);
			wait_past(&p, 100);
			smlm_op_ret(&p.code, 0, 1);
			host_open(unit, &h, &p, TICK_HZ, 0);
			(void)run_out(unit, &h, 0, GRANT, &spent);
			objects = smlm_engine_peers(h.e, 0)->slots[0].objects;
			frontier = smlm_frontier(objects, SMLM_SPACE_HEAP);
			before = copied;
			(void)run_out(unit, &h, 101, GRANT, &spent);
			SMLM_CHECK_EQ(unit, frame_of(&h, 0)[VIEW + 2],
			    texts[t].bytes * 8);
			SMLM_CHECK_EQ(unit, copied - before, full ? 0 :
			    texts[t].copied);
			SMLM_CHECK_EQ(unit, smlm_frontier(objects,
			    SMLM_SPACE_HEAP), frontier);
			host_close(&h);
		}
}

/* The traces of two runs. */
typedef struct {
	uint8_t	bytes[1 << 16];
	size_t	count;
} traced_t;

static traced_t traces[2], *traced;

static bool
take_trace(void *ctx SMLM_UNUSED, const void *bytes, size_t count)
{
	if (count > sizeof(traced->bytes) - traced->count)
		return (false);
	memcpy(traced->bytes + traced->count, bytes, count);
	traced->count += count;
	return (true);
}

/*
 * A trace has no byte of a text, and is the same whether the host takes the texts
 * or not.
 */
static void
test_trace(smlm_unit_t *unit)
{
	const smlm_config_t cfg = { .apps = 1, .normal_bytes = 1 << 17 };
	program_t p = { .code.size = 0 };
	uint8_t text[8];

	talker(&p, LEAST_RING);
	for (uint32_t takes = 0; takes < 2; takes++) {
		const smlm_port_t port = { .ctx = &(host_t){ .clock = 0 },
		    .now = now, .alarm = alarm, .trace = take_trace,
		    .tick_hz = TICK_HZ };
		smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };
		host_t h = { .image = smlm_unit_alloc(IMAGE_MAX) };
		const smlm_image_t image = { .bytes = h.image,
		    .size = image_of(&p, h.image) };
		told_t told = { .told = 0 };
		smlm_result_t r;

		traced = &traces[takes];
		SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
		arena.base = h.normal = smlm_unit_alloc(arena.bytes);
		SMLM_CHECK_EQ(unit, smlm_init(&h.e, &arena, 1, &cfg, &port),
		    SMLM_OK);
		SMLM_CHECK_EQ(unit, smlm_load(h.e, &image, NULL, NULL),
		    SMLM_OK);
		SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
		do {
			r = smlm_run(h.e, 64, SMLM_NEVER);
			while (takes != 0 && take_item(unit, &h, &told))
				continue;
		} while (r.reason == SMLM_RUN_GRANT);
		SMLM_CHECK_EQ(unit, told.records != 0, takes != 0);
		host_close(&h);
	}
	SMLM_CHECK(unit, traces[0].count > 1000 &&
	    traces[0].count == traces[1].count &&
	    memcmp(traces[0].bytes, traces[1].bytes, traces[0].count) == 0);
	for (uint32_t from = 0; from < SHOWN; from++) {
		for (uint32_t i = 0; i < sizeof(text); i++)
			text[i] = letter(from + i);
		for (size_t at = 0; at + sizeof(text) <= traced->count; at++)
			SMLM_CHECK(unit, memcmp(traced->bytes + at, text,
			    sizeof(text)) != 0);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_records),
	SMLM_UNIT_CASE(test_cut),
	SMLM_UNIT_CASE(test_same_run),
	SMLM_UNIT_CASE(test_views),
	SMLM_UNIT_CASE(test_release),
	SMLM_UNIT_CASE(test_restarts),
	SMLM_UNIT_CASE(test_apps),
	SMLM_UNIT_CASE(test_silent),
	SMLM_UNIT_CASE(test_speakers),
	SMLM_UNIT_CASE(test_costs),
	SMLM_UNIT_CASE(test_trace),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
