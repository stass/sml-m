/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A snapshot of an engine whose processes run, wait, sleep, have faulted, start
 * again and have ended: that it says of each what the test set up, that it fits
 * any buffer whole or says what is left out, and that the engine goes on as if
 * nobody had taken it.
 */

#include <stddef.h>
#include <stdint.h>

#include "snapshot.h"
#include "snapshot_text.h"
#include "timed_programs.h"

#define	APPS		2u
#define	PROCESSES	6u
#define	WHOLE		SMLM_SNAPSHOT_BYTES(APPS, PROCESSES)
#define	AT		1000u
#define	DAY_US		86400000000u
/* The calls below the entry function: with that of the entry, two past the most. */
#define	DEPTH		(SMLM_SNAPSHOT_CALLERS + 1)
/* The slot of a function's own in which it keeps the record of its call. */
#define	CALL_AT		6u

/*
 * What the programs compute: a word in the frame that calls, one in the frame that
 * runs, one that a process sends, one in its heap, one that it returns and one in
 * the frame of a process that a fault ended.
 */
enum {
	IN_CALLER = 0x5EC4E1,
	IN_FRAME = 0x5EC4E2,
	IN_MESSAGE = 0x5EC4E3,
	IN_HEAP = 0x5EC4E4,
	RETURNED = 0x5EC4E5,
	IN_ENDED = 0x5EC4E7,
	SECRETS = 6,
};
static const uint32_t secrets[SECRETS] = { IN_CALLER, IN_FRAME, IN_MESSAGE,
	IN_HEAP, RETURNED, IN_ENDED };

enum { WAITER, SLEEPER, FAULTED, SPINNER };

/* The places in the code that the two programs below note. */
typedef struct {
	uint32_t	entry;		/* where the waiter's first call goes on */
	uint32_t	deeper[2];	/* and those of its two functions */
	uint32_t	receive[2];
	uint32_t	sleep;
	uint32_t	divide;
	uint32_t	spin;
	uint32_t	again;		/* where the caller of the second's goes on */
	uint32_t	again_divide;
} places_t;

/* The trace of the engine that is being tested, and how much of it there is. */
static uint8_t trace[1 << 16];
static size_t trace_bytes;

static bool
record_trace(void *ctx SMLM_UNUSED, const void *record, size_t count)
{
	if (count > sizeof(trace) - trace_bytes)
		abort();
	memcpy(trace + trace_bytes, record, count);
	trace_bytes += count;
	return (true);
}

static uint32_t
divide(program_t *p)
{
	uint32_t place;

	word_in(p, 10, IN_ENDED);
	word_in(p, 11, 0);
	place = smlm_asm_next_pc(&p->code);
	smlm_op_divu(&p->code, 10, 11);
	smlm_op_ret(&p->code, 0, 1);
	return (place);
}

/*
 * One of two functions that call each other, as often as slot 0 says, and then
 * receive: so no two frames that follow each other go on at one place.
 */
static void
deeper(program_t *p, uint32_t other, uint32_t *goes_on, uint32_t *receives)
{
	smlm_label_t more = smlm_asm_label(&p->code);

	p->functions[p->function_count++] = FUNCTION(
	    smlm_asm_next_pc(&p->code), 12);
	word_in(p, 9, IN_FRAME);
	smlm_op_jnz(&p->code, 0, more);
	*receives = smlm_asm_next_pc(&p->code);
	receive(p, 1);
	smlm_op_ret(&p->code, 0, 0);
	smlm_asm_place(&p->code, more);
	figure_in(p, CALL_AT + 1, 0);
	smlm_op_add(&p->code, CALL_AT + 1, 0);
	figure_in(p, 5, 1);
	smlm_op_sub(&p->code, CALL_AT + 1, 5);
	smlm_op_call(&p->code, CALL_AT, other);
	*goes_on = smlm_asm_next_pc(&p->code);
	smlm_op_ret(&p->code, 0, 0);
}

/* An app of a process that waits, one that sleeps, one that faults, one that runs. */
static void
first_program(program_t *p, places_t *at)
{
	smlm_label_t again;

	registering(p, 12, 2);
	p->classes[WAITER].stack_bytes = 512;
	timer(p, 0, 4, DAY_US, false, 1);
	word_in(p, 11, IN_CALLER);
	figure_in(p, 7, DEPTH);
	smlm_op_call(&p->code, CALL_AT, 4);
	at->entry = smlm_asm_next_pc(&p->code);
	smlm_op_ret(&p->code, 0, 0);

	function(p, 12, WORD, 64);
	send_word(p, SLEEPER, IN_MESSAGE);
	send_word(p, SLEEPER, 8);
	pair_in(p, 0, DAY_US);
	smlm_op_due(&p->code, 0, 0);
	at->sleep = smlm_asm_next_pc(&p->code);
	smlm_op_sleep(&p->code, 0);
	smlm_op_ret(&p->code, 0, 0);

	without_mailbox(p, 12);
	at->divide = divide(p);

	without_mailbox(p, 4);
	text_in(p, 0, 3, (const uint8_t[]){ IN_HEAP >> 24, IN_HEAP >> 16 & 0xFF,
	    IN_HEAP >> 8 & 0xFF, IN_HEAP & 0xFF }, 4);
	again = smlm_asm_here(&p->code);
	at->spin = smlm_asm_next_pc(&p->code);
	smlm_op_jmp(&p->code, again);

	deeper(p, 5, &at->deeper[0], &at->receive[0]);
	deeper(p, 4, &at->deeper[1], &at->receive[1]);
}

/* An app of a process that faults in a call and starts again, and one that returns. */
static void
second_program(program_t *p, places_t *at)
{
	without_mailbox(p, 4);
	smlm_op_call(&p->code, 0, 2);
	at->again = smlm_asm_next_pc(&p->code);
	smlm_op_ret(&p->code, 0, 0);
	p->restarts[p->restart_count++] = (smlm_restart_t){ .class_index = 0,
	    .on_fault = SMLM_IMAGE_FAULT_POLICY_RESTART,
	    .on_exit = SMLM_IMAGE_EXIT_POLICY_STOP, .limit = 16,
	    .window_ms = 1000 };
	without_mailbox(p, 4);
	word_in(p, 0, RETURNED);
	smlm_op_ret(&p->code, 0, 1);
	p->functions[p->function_count++] = FUNCTION(
	    smlm_asm_next_pc(&p->code), 12);
	at->again_divide = divide(p);
}

/* Both apps, loaded, with the clock at AT. */
static void
both_load(smlm_unit_t *unit, host_t *h, places_t *at)
{
	program_t p[APPS] = { 0 };
	bool loaded;

	first_program(&p[0], at);
	second_program(&p[1], at);
	trace_bytes = 0;
	hosts_load_on(unit, h, p, APPS, &(smlm_port_t){ .tick_hz = TICK_HZ,
	    .trace = record_trace }, (smlm_config_t){ 0 }, &loaded);
	SMLM_CHECK(unit, loaded);
	h->clock = AT;
}

static void
both_run(smlm_unit_t *unit, host_t *h, places_t *at)
{
	both_load(unit, h, at);
	SMLM_CHECK_EQ(unit, smlm_start(h->e), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_run(h->e, GRANT, SMLM_NEVER).reason,
	    SMLM_RUN_GRANT);
}

typedef struct {
	smlm_snapshot_engine_fields_t	engine;
	smlm_snapshot_app_fields_t	apps[APPS];
	smlm_snapshot_process_fields_t	processes[PROCESSES];
} decoded_t;

static void
check_record(smlm_unit_t *unit, const uint8_t *at, size_t size, uint32_t kind)
{
	SMLM_CHECK(unit, smlm_snapshot_get_le(at, 4) ==
	    (SMLM_SNAPSHOT_MARK | kind));
	SMLM_CHECK(unit, smlm_snapshot_get_le(at + size - 4, 4) ==
	    smlm_snapshot_sum(at, size - 4));
}

/* Takes a snapshot of h and gives the fields of all of its records. */
static void
take(smlm_unit_t *unit, const host_t *h, decoded_t *d)
{
	static const uint32_t processes[APPS] = { 4, 2 };
	uint8_t bytes[WHOLE];
	size_t at = SMLM_SNAPSHOT_ENGINE_SIZE, n = 0;

	SMLM_CHECK(unit, smlm_snapshot(h->e, bytes, sizeof(bytes)) == WHOLE);
	check_record(unit, bytes, SMLM_SNAPSHOT_ENGINE_SIZE,
	    SMLM_SNAPSHOT_RECORD_KIND_ENGINE);
	smlm_snapshot_get_engine(bytes, &d->engine);
	for (uint32_t a = 0; a < APPS; a++) {
		check_record(unit, bytes + at, SMLM_SNAPSHOT_APP_SIZE,
		    SMLM_SNAPSHOT_RECORD_KIND_APP);
		smlm_snapshot_get_app(bytes + at, &d->apps[a]);
		at += SMLM_SNAPSHOT_APP_SIZE;
		SMLM_CHECK(unit, d->apps[a].app == a + 1 &&
		    d->apps[a].processes == processes[a]);
		for (uint32_t i = 0; i < processes[a]; i++, n++) {
			check_record(unit, bytes + at,
			    SMLM_SNAPSHOT_PROCESS_SIZE,
			    SMLM_SNAPSHOT_RECORD_KIND_PROCESS);
			smlm_snapshot_get_process(bytes + at,
			    &d->processes[n]);
			at += SMLM_SNAPSHOT_PROCESS_SIZE;
			SMLM_CHECK(unit, d->processes[n].app == a + 1 &&
			    d->processes[n].process == i &&
			    d->processes[n].class_index == i);
		}
	}
	SMLM_CHECK(unit, at == WHOLE);
}

/* Place i of those at places. */
static uint32_t
place(const uint8_t *places, uint32_t i)
{
	return ((uint32_t)smlm_snapshot_get_le(places + 4 * i, 4));
}

/* Whether the heap has just the room that p says is left of it. */
static bool
heap_agrees(const host_t *h, uint32_t process,
    const smlm_snapshot_process_fields_t *p)
{
	const smlm_objects_t *objects =
	    smlm_engine_peers(h->e, 0)->slots[process].objects;
	const uint32_t left = p->heap_words - p->heap_used;

	return (p->heap_used < p->heap_words &&
	    smlm_heap_has_room(objects, left) &&
	    !smlm_heap_has_room(objects, left + 1));
}

static void
test_waits(smlm_unit_t *unit)
{
	const smlm_snapshot_process_fields_t *p;
	places_t at;
	decoded_t d;
	host_t h;

	both_run(unit, &h, &at);
	take(unit, &h, &d);
	SMLM_CHECK(unit, d.engine.format == SMLM_SNAPSHOT_FORMAT &&
	    d.engine.instructions == SMLM_IMAGE_MINOR_VERSION &&
	    d.engine.bytes == WHOLE && d.engine.whole == WHOLE &&
	    d.engine.clock == AT && d.engine.tick_hz == TICK_HZ &&
	    d.engine.apps == APPS);
	SMLM_CHECK(unit, d.apps[0].state == SMLM_APP_RUNNING &&
	    d.apps[0].quiet == 1 && d.apps[1].state == SMLM_APP_RUNNING);

	p = &d.processes[WAITER];
	SMLM_CHECK_EQ(unit, p->activity, SMLM_SNAPSHOT_ACTIVITY_WAITS);
	SMLM_CHECK_EQ(unit, p->operation, SMLM_ISA_OPCODE_RECV);
	SMLM_CHECK_EQ(unit, p->place, at.receive[DEPTH % 2]);
	for (uint32_t i = 0; i < SMLM_SNAPSHOT_CALLERS; i++)
		SMLM_CHECK_EQ(unit, place(p->callers, i),
		    at.deeper[(DEPTH - 1 - i) % 2]);
	SMLM_CHECK_EQ(unit, p->frames, DEPTH + 1);
	SMLM_CHECK_EQ(unit, p->stack_used, (DEPTH + 1) * (CALL_AT + 1));
	SMLM_CHECK_EQ(unit, p->stack_words, 128);
	SMLM_CHECK(unit, p->due == SMLM_NEVER && p->oldest == SMLM_NEVER);
	SMLM_CHECK_EQ(unit, p->registrations, 1);
	/* The ring is 16 words, of which each registration has one for its marker. */
	SMLM_CHECK_EQ(unit, p->mailbox_words, 14);
	SMLM_CHECK(unit, p->fired == 0 && p->messages == 0 &&
	    p->mailbox_used == 0);
	SMLM_CHECK(unit, p->heap_used == 0 && heap_agrees(&h, WAITER, p));

	p = &d.processes[SLEEPER];
	SMLM_CHECK_EQ(unit, p->activity, SMLM_SNAPSHOT_ACTIVITY_WAITS);
	SMLM_CHECK_EQ(unit, p->operation, SMLM_ISA_OPCODE_SLEEP);
	SMLM_CHECK(unit, p->place == at.sleep && place(p->callers, 0) == 0 &&
	    p->frames == 0 && p->stack_used == 0);
	SMLM_CHECK(unit, p->due > DAY_US && p->due <= DAY_US + AT + 1);
	SMLM_CHECK(unit, p->messages == 2 && p->mailbox_used > 2 &&
	    p->oldest == 0 && p->registrations == 0);

	p = &d.processes[SPINNER];
	SMLM_CHECK_EQ(unit, p->activity, SMLM_SNAPSHOT_ACTIVITY_READY);
	SMLM_CHECK(unit, p->place == at.spin &&
	    p->operation == SMLM_ISA_OPCODE_JMP && p->mailbox_words == 0);
	SMLM_CHECK(unit, p->heap_used >= 2 && heap_agrees(&h, SPINNER, p));
	host_close(&h);
}

static void
test_ends(smlm_unit_t *unit)
{
	const smlm_snapshot_process_fields_t *p;
	places_t at;
	decoded_t d;
	host_t h;

	both_run(unit, &h, &at);
	take(unit, &h, &d);
	p = &d.processes[FAULTED];
	SMLM_CHECK_EQ(unit, p->activity, SMLM_SNAPSHOT_ACTIVITY_STOPPED);
	SMLM_CHECK(unit, p->operation == SMLM_SNAPSHOT_NO_OPERATION &&
	    p->place == 0 && p->due == SMLM_NEVER);
	SMLM_CHECK(unit, p->end == SMLM_END_FAULTED && p->faults == 1 &&
	    p->fault == SMLM_ISA_FAULT_DIVIDE_BY_ZERO &&
	    p->fault_place == at.divide && place(p->fault_callers, 0) == 0);
	p = &d.processes[4];
	SMLM_CHECK_EQ(unit, p->activity, SMLM_SNAPSHOT_ACTIVITY_RESTARTING);
	SMLM_CHECK(unit, p->due == AT + 1000 && p->restarts == 0);
	SMLM_CHECK(unit, p->end == SMLM_END_FAULTED &&
	    p->fault_place == at.again_divide &&
	    place(p->fault_callers, 0) == at.again &&
	    place(p->fault_callers, 1) == 0);
	p = &d.processes[5];
	SMLM_CHECK(unit, p->activity == SMLM_SNAPSHOT_ACTIVITY_STOPPED &&
	    p->end == SMLM_END_RETURNED && p->faults == 0 && p->fault == 0);

	/* Its next process keeps what is told of the last. */
	h.clock = p[-1].due;
	(void)smlm_run(h.e, GRANT, SMLM_NEVER);
	take(unit, &h, &d);
	p = &d.processes[4];
	SMLM_CHECK(unit, p->restarts == 1 && p->faults == 2 &&
	    place(p->fault_callers, 0) == at.again);

	SMLM_CHECK_EQ(unit, smlm_stop(h.e, (smlm_app_id_t){ .number = 1 }),
	    SMLM_OK);
	take(unit, &h, &d);
	SMLM_CHECK(unit, d.apps[0].state == SMLM_APP_STOPPED &&
	    d.apps[0].quiet == 0 && d.apps[1].state == SMLM_APP_RUNNING);
	(void)smlm_run(h.e, GRANT, SMLM_NEVER);
	take(unit, &h, &d);
	p = &d.processes[SLEEPER];
	SMLM_CHECK(unit, d.apps[0].quiet == 1 &&
	    p->activity == SMLM_SNAPSHOT_ACTIVITY_STOPPED &&
	    p->end == SMLM_END_STOPPED && p->discarded == 2 &&
	    p->messages == 0);
	host_close(&h);
}

/* Before the start, and of a process whose stack is still being cleared. */
static void
test_begins(smlm_unit_t *unit)
{
	program_t p = { 0 };
	uint8_t bytes[SMLM_SNAPSHOT_BYTES(1, 1)];
	smlm_snapshot_process_fields_t v;
	uint32_t spent = 0;
	places_t at;
	decoded_t d;
	host_t h;

	both_load(unit, &h, &at);
	take(unit, &h, &d);
	SMLM_CHECK(unit, d.apps[0].state == SMLM_APP_ADMITTED &&
	    d.apps[1].state == SMLM_APP_ADMITTED);
	host_close(&h);

	without_mailbox(&p, 12);
	p.classes[0].stack_bytes = 512;
	(void)divide(&p);
	p.restarts[p.restart_count++] = (smlm_restart_t){
	    .on_fault = SMLM_IMAGE_FAULT_POLICY_RESTART,
	    .on_exit = SMLM_IMAGE_EXIT_POLICY_STOP, .limit = 16,
	    .window_ms = 1000 };
	trace_bytes = 0;
	host_open(unit, &h, &p, TICK_HZ, 0);
	h.clock = run_out(unit, &h, 0, GRANT, &spent);
	(void)smlm_run(h.e, SMLM_SCHED_TIMER_TRANCHE, SMLM_NEVER);
	SMLM_CHECK(unit, smlm_snapshot(h.e, bytes, sizeof(bytes)) ==
	    sizeof(bytes));
	smlm_snapshot_get_process(bytes + SMLM_SNAPSHOT_BYTES(1, 0), &v);
	SMLM_CHECK(unit, v.activity == SMLM_SNAPSHOT_ACTIVITY_STARTS &&
	    v.operation == SMLM_SNAPSHOT_NO_OPERATION && v.restarts == 1 &&
	    v.end == SMLM_END_FAULTED);
	host_close(&h);
}

/*
 * The snapshot in each size of buffer: whole records in their order, the same
 * bytes as in the whole, nothing written behind them, and the first record says
 * what the whole takes.  The reader finds nothing damaged in any.
 */
static void
test_every_size(smlm_unit_t *unit)
{
	uint8_t whole[WHOLE];
	smlm_snapshot_engine_fields_t e;
	size_t n, next = SMLM_SNAPSHOT_ENGINE_SIZE, before = 0;
	uint8_t *exact;
	char *text;
	size_t text_bytes;
	places_t at;
	FILE *to;
	host_t h;

	both_run(unit, &h, &at);
	SMLM_CHECK(unit, smlm_snapshot(h.e, whole, WHOLE) == WHOLE);
	for (size_t size = 0; size <= WHOLE + 3; size++) {
		exact = smlm_unit_alloc(size + (size == 0));
		memset(exact, 0xA5, size);
		n = smlm_snapshot(h.e, exact, size);
		for (size_t i = n; i < size; i++)
			SMLM_CHECK_EQ(unit, exact[i], 0xA5);
		if (n != before) {
			SMLM_CHECK(unit, n == next && size == n);
			next += n < WHOLE && smlm_snapshot_get_le(whole + n, 4) ==
			    (SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_APP) ?
			    SMLM_SNAPSHOT_APP_SIZE : SMLM_SNAPSHOT_PROCESS_SIZE;
			before = n;
		}
		if (n > 0) {
			smlm_snapshot_get_engine(exact, &e);
			SMLM_CHECK(unit, e.bytes == n && e.whole == WHOLE);
			SMLM_CHECK(unit, memcmp(exact +
			    SMLM_SNAPSHOT_ENGINE_SIZE, whole +
			    SMLM_SNAPSHOT_ENGINE_SIZE, n -
			    SMLM_SNAPSHOT_ENGINE_SIZE) == 0);
			to = open_memstream(&text, &text_bytes);
			SMLM_CHECK_EQ(unit, snapshot_text(to, exact, n, NULL,
			    0), SNAPSHOT_TOLD);
			fclose(to);
			SMLM_CHECK_EQ(unit, strstr(text, "left out") != NULL,
			    n < WHOLE);
			free(text);
		}
		free(exact);
	}
	SMLM_CHECK(unit, before == WHOLE);
	host_close(&h);
}

/* Whether the three low bytes of word, all that a place has, are in bytes. */
static bool
holds_word(const uint8_t *bytes, size_t size, uint32_t word)
{
	const uint8_t up[] = { (uint8_t)word, (uint8_t)(word >> 8),
	    (uint8_t)(word >> 16) };
	const uint8_t down[] = { up[2], up[1], up[0] };

	for (size_t i = 0; i + sizeof(up) <= size; i++)
		if (memcmp(bytes + i, up, sizeof(up)) == 0 ||
		    memcmp(bytes + i, down, sizeof(down)) == 0)
			return (true);
	return (false);
}

static size_t
arena_bytes(void)
{
	const smlm_config_t cfg = { .apps = APPS, .normal_bytes = 1 << 17 };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	if (smlm_size_arenas(&arena, 1, &cfg) != SMLM_OK)
		abort();
	return (arena.bytes);
}

/* No word that a program computed is in the snapshot, and each is in the engine. */
static void
test_holds_no_data(smlm_unit_t *unit)
{
	uint8_t bytes[WHOLE];
	places_t at;
	host_t h;

	both_run(unit, &h, &at);
	SMLM_CHECK(unit, smlm_snapshot(h.e, bytes, WHOLE) == WHOLE);
	for (size_t i = 0; i < SECRETS; i++) {
		SMLM_CHECK(unit, holds_word(h.normal, arena_bytes(),
		    secrets[i]));
		SMLM_CHECK(unit, !holds_word(bytes, WHOLE, secrets[i]));
	}
	host_close(&h);
}

/* The reader finds the image of each app among them by the snapshot alone. */
static void
test_finds_image(smlm_unit_t *unit)
{
	static const char *const paths[APPS] = { "second.img", "first.img" };
	static uint8_t files[APPS][IMAGE_MAX];
	program_t p[APPS] = { 0 };
	snapshot_image_t images[APPS];
	uint8_t bytes[WHOLE];
	size_t size, length;
	const char *first;
	places_t at;
	host_t h;
	char *text;
	FILE *to;

	both_run(unit, &h, &at);
	SMLM_CHECK(unit, smlm_snapshot(h.e, bytes, WHOLE) == WHOLE);
	first_program(&p[1], &at);
	second_program(&p[0], &at);
	for (size_t i = 0; i < APPS; i++) {
		size = image_of(&p[i], files[i]);
		SMLM_CHECK(unit, snapshot_image_read(&images[i], paths[i],
		    files[i], size));
		SMLM_CHECK(unit, !images[i].source.has_debug &&
		    !images[i].lines_refused);
	}
	to = open_memstream(&text, &length);
	SMLM_CHECK_EQ(unit, snapshot_text(to, bytes, WHOLE, images, APPS),
	    SNAPSHOT_TOLD);
	fclose(to);
	first = strstr(text, "app 1: running, 4 processes\n  runs first.img, ");
	SMLM_CHECK(unit, first != NULL && strstr(first,
	    "app 2: running, 2 processes\n  runs second.img, ") != NULL);
	free(text);
	host_close(&h);
}

/* Runs both apps on short grants, and takes a snapshot after each where asked. */
static void
run_in_parts(smlm_unit_t *unit, bool taking, uint8_t *arena, size_t size)
{
	uint8_t bytes[WHOLE];
	uint8_t *before;
	places_t at;
	host_t h;

	both_load(unit, &h, &at);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	before = smlm_unit_alloc(size);
	for (uint32_t i = 0; i < 60; i++) {
		(void)smlm_run(h.e, 500, SMLM_NEVER);
		h.clock += 100;
		if (!taking)
			continue;
		memcpy(before, h.normal, size);
		SMLM_CHECK_EQ(unit, smlm_snapshot(h.e, bytes,
		    i % 2 == 0 ? WHOLE : WHOLE / 2) != 0, true);
		SMLM_CHECK(unit, memcmp(before, h.normal, size) == 0);
	}
	/* A buffer in the engine's own memory is refused. */
	SMLM_CHECK(unit, smlm_snapshot(h.e, h.normal + size - 1, WHOLE) == 0);
	memcpy(arena, h.normal, size);
	free(before);
	host_close(&h);
}

/* The engine is the same behind a snapshot, byte for byte, and so is its trace. */
static void
test_changes_nothing(smlm_unit_t *unit)
{
	const size_t bytes = arena_bytes();
	uint8_t *ends, *trace_without;
	size_t without;

	ends = smlm_unit_alloc(bytes);
	run_in_parts(unit, false, ends, bytes);
	without = trace_bytes;
	trace_without = smlm_unit_alloc(without + 1);
	memcpy(trace_without, trace, without);
	run_in_parts(unit, true, ends, bytes);
	SMLM_CHECK(unit, without > 0 && trace_bytes == without &&
	    memcmp(trace, trace_without, without) == 0);
	free(trace_without);
	free(ends);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_waits),
	SMLM_UNIT_CASE(test_ends),
	SMLM_UNIT_CASE(test_begins),
	SMLM_UNIT_CASE(test_every_size),
	SMLM_UNIT_CASE(test_holds_no_data),
	SMLM_UNIT_CASE(test_finds_image),
	SMLM_UNIT_CASE(test_changes_nothing),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
