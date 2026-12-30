/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The writer of a snapshot: what each app and each process of an engine does, as
 * records of numbers.  It only reads the engine.  No word of a program's data is
 * among the numbers: of a stack it reads the words in which the interpreter keeps
 * where a call goes on, of a mailbox the lengths of the records, of a heap how
 * far it is filled.
 *
 * SMLM_SNAPSHOT_SEED_CUT_UNSAID, SMLM_SNAPSHOT_SEED_FRAMES_UNSAID,
 * SMLM_SNAPSHOT_SEED_HALF_RECORD, SMLM_SNAPSHOT_SEED_ALL_READY,
 * SMLM_SNAPSHOT_SEED_SLOT_COPIED and SMLM_SNAPSHOT_SEED_SUM_SHORT plant a fault that
 * the tests must catch.
 */

#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>

#include "admission.h"
#include "engine.h"
#include "frame.h"
#include "interp.h"
#include "load.h"
#include "mailbox.h"
#include "object.h"
#include "peers.h"
#include "registrations.h"
#include "scheduler.h"
#include "smlm_image.h"
#include "smlmicro.h"
#include "snapshot.h"
#include "timers.h"

static_assert(SMLM_SNAPSHOT_BYTES(1, 0) ==
    SMLM_SNAPSHOT_ENGINE_SIZE + SMLM_SNAPSHOT_APP_SIZE &&
    SMLM_SNAPSHOT_BYTES(0, 1) ==
    SMLM_SNAPSHOT_ENGINE_SIZE + SMLM_SNAPSHOT_PROCESS_SIZE,
    "the size that a host reserves is the size of the records");
static_assert(SMLM_SNAPSHOT_PROCESS_CALLERS_SIZE ==
    SMLM_SNAPSHOT_CALLERS * sizeof(uint32_t) &&
    SMLM_SNAPSHOT_PROCESS_FAULT_CALLERS_SIZE ==
    SMLM_HEALTH_CALLERS * sizeof(uint32_t), "a place takes four bytes");
static_assert(SMLM_DUE_NEVER == UINT64_MAX && SMLM_NEVER == UINT64_MAX,
    "a time that there is not is all ones");

/*
 * The buffer, the bytes of it that are written, and those of all the records
 * asked for so far, saturating.  The two part at the first record that does not
 * fit, and no later one is written.
 */
typedef struct {
	uint8_t		*bytes;
	size_t		 size;
	size_t		 written;
	uint32_t	 whole;
} writer_t;

/* Room for the next record, of size bytes, or NULL where it is left out. */
static uint8_t *
next_record(writer_t *w, uint32_t size)
{
	uint8_t *at = NULL;

	if (w->written == w->whole && size <= w->size - w->written) {
		at = w->bytes + w->written;
		w->written += size;
	}
#ifdef SMLM_SNAPSHOT_SEED_HALF_RECORD
	/* Seeded fault: the bytes of a record that does not fit are counted. */
	else if (w->written == w->whole)
		w->written = w->size;
#endif
	if (ckd_add(&w->whole, w->whole, size))
		w->whole = UINT32_MAX;
	return (at);
}

/* Ends the record of size bytes at at, all stored but its checksum. */
static void
seal(uint8_t *at, size_t size)
{
	const size_t before = size - sizeof(uint32_t);

	smlm_snapshot_put_le(at + before, smlm_snapshot_sum(at, before),
	    sizeof(uint32_t));
}

static void
put_place(uint8_t *places, uint32_t index, uint32_t place)
{
	smlm_snapshot_put_le(places + index * sizeof(place), place,
	    sizeof(place));
}

/*
 * The callers of the process that lives in s, the innermost first and a run of
 * equal ones once, as many as have room, and the count of all its frames' callers.
 * Each frame but the first has its record in the word before it, which says how
 * far down its caller's frame starts: the base falls at every turn, so the walk
 * ends with the stack.
 */
static void
put_callers(const smlm_process_slot_t *s, smlm_snapshot_process_fields_t *v)
{
	uint32_t base = smlm_process_base(s->process).raw, count = 0, last = 0;
	smlm_frame_record_t record;

	while (base > 0) {
		record = smlm_frame_record_read(s->stack[base - 1]);
		if (record.slot >= base)
			return;
		base -= 1 + record.slot;
#ifndef SMLM_SNAPSHOT_SEED_FRAMES_UNSAID
		v->frames++;
#else
		/* Seeded fault: the callers left out are not counted. */
		v->frames = count;
#endif
		if (count == SMLM_SNAPSHOT_CALLERS ||
		    (count > 0 && record.pc == last))
			continue;
		put_place(v->callers, count++, record.pc);
		last = record.pc;
	}
}

/* What the process that lives in s does and how much it has in use. */
static void
put_live(const smlm_engine_t *e, const smlm_peers_t *peers, uint32_t process,
    smlm_snapshot_process_fields_t *v)
{
	const smlm_process_slot_t *s = &peers->slots[process];

	v->stack_words = smlm_process_stack_words(s->process);
	v->due = smlm_timers_due(peers->timers, peers->app,
	    smlm_slot_wait_entry(s));
	if (s->starting != 0) {
		v->activity = SMLM_SNAPSHOT_ACTIVITY_STARTS;
		return;
	}
	v->activity = SMLM_SNAPSHOT_ACTIVITY_READY;
#ifndef SMLM_SNAPSHOT_SEED_ALL_READY
	/* Seeded fault: without this, a process that waits is ready. */
	if (!smlm_sched_ready(&smlm_engine_scheduler(e)->apps[peers->app].slots,
	    process))
		v->activity = SMLM_SNAPSHOT_ACTIVITY_WAITS;
#else
	(void)e;
#endif
	v->place = smlm_process_pc(s->process).raw;
	v->operation = smlm_opcode_at(smlm_code_bytes(
	    smlm_engine_app(e, peers->app)), v->place);
	v->stack_used = smlm_process_base(s->process).raw;
	put_callers(s, v);
#ifdef SMLM_SNAPSHOT_SEED_SLOT_COPIED
	/* Seeded fault: a word of the running frame is in the snapshot. */
	v->discarded = s->stack[v->stack_used + 9];
#endif
}

/* What waits in the mailbox of the slot, and what its process is registered for. */
static void
put_inbox(const smlm_inbox_t *inbox, smlm_snapshot_process_fields_t *v)
{
	/* A copy: taking its records out leaves the ring as it is. */
	smlm_mailbox_t mailbox = inbox->mailbox;

	v->mailbox_words = mailbox.area;
	v->mailbox_used = mailbox.messages;
	v->messages = smlm_mailbox_discard(&mailbox, UINT32_MAX);
	for (uint32_t i = 0; i < inbox->registrations.count; i++) {
		v->registrations += inbox->registrations.slots[i].open;
		v->fired += inbox->registrations.slots[i].firings != 0;
	}
}

/* How the last process of the slot ended, as the engine tells its host. */
static void
put_end(const smlm_engine_t *e, smlm_app_id_t app, uint32_t process,
    const smlm_process_slot_t *s, const smlm_process_health_t *health,
    smlm_snapshot_process_fields_t *v)
{
	uint32_t callers[SMLM_HEALTH_CALLERS];
	uint32_t count;

	v->restarts = health->restarts;
	v->faults = health->faults;
	v->end = health->end;
	v->discarded += health->discarded;
	if (health->end != SMLM_END_FAULTED)
		return;
	v->fault = s->end.fault;
	v->fault_place = health->fault_at;
	count = smlm_health_callers(e, app, process, callers);
	for (uint32_t i = 0; i < count; i++)
		put_place(v->fault_callers, i, callers[i]);
}

static void
write_process(const smlm_engine_t *e, smlm_app_id_t app,
    const smlm_peers_t *peers, uint32_t process, uint8_t *out)
{
	const smlm_process_slot_t *s = &peers->slots[process];
	smlm_snapshot_process_fields_t v = {
		.kind = SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_PROCESS,
		.app = app.number, .process = process,
		.class_index = s->class_index,
		.activity = SMLM_SNAPSHOT_ACTIVITY_STOPPED,
		.operation = SMLM_SNAPSHOT_NO_OPERATION,
		.due = SMLM_NEVER, .oldest = SMLM_NEVER };
	smlm_process_health_t health = { 0 };
	smlm_collections_t collections;

	(void)smlm_health_process(e, app, process, &health);
	if (health.state == SMLM_PROCESS_LIVE) {
		put_live(e, peers, process, &v);
	} else if (health.state == SMLM_PROCESS_RESTARTING) {
		v.activity = SMLM_SNAPSHOT_ACTIVITY_RESTARTING;
		if (s->restarts != NULL)
			v.due = smlm_timers_due(peers->timers, peers->app,
			    smlm_slot_restart_entry(s));
	}
	if (s->objects != NULL) {
		v.heap_used = smlm_heap_used(s->objects);
		v.heap_words = smlm_heap_words(s->objects);
		collections = smlm_objects_collections(s->objects);
		v.collections = collections.count > UINT32_MAX ? UINT32_MAX :
		    (uint32_t)collections.count;
	}
	if (s->inbox != NULL)
		put_inbox(s->inbox, &v);
	(void)smlm_engine_oldest_item(e, peers->app, process, &v.oldest);
	put_end(e, app, process, s, &health, &v);
	smlm_snapshot_put_process(out, &v);
	seal(out, SMLM_SNAPSHOT_PROCESS_SIZE);
}

static void
write_app(const smlm_engine_t *e, smlm_app_id_t app,
    const smlm_app_health_t *health, uint8_t *out)
{
	const smlm_code_t *code = smlm_engine_app(e, app.number - 1);
	const uint32_t bytes = smlm_code_length(code).raw;

	smlm_snapshot_put_app(out, &(smlm_snapshot_app_fields_t){
	    .kind = SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_APP,
	    .app = app.number, .state = health->state,
	    .processes = health->processes, .quiet = health->quiet,
	    .given_heap = health->given_heap_bytes, .code_bytes = bytes,
#ifndef SMLM_SNAPSHOT_SEED_SUM_SHORT
	    .code_sum = smlm_snapshot_sum(smlm_code_bytes(code), bytes)
#else
	    /* Seeded fault: the last byte of the code is left out. */
	    .code_sum = smlm_snapshot_sum(smlm_code_bytes(code), bytes - 1)
#endif
	    });
	seal(out, SMLM_SNAPSHOT_APP_SIZE);
}

/* The engine's clock, which each app that has processes reads; 0 without one. */
static uint64_t
clock_of(const smlm_engine_t *e, uint32_t apps)
{
	const smlm_peers_t *peers;

	for (uint32_t i = 0; i < apps; i++) {
		peers = smlm_engine_peers(e, i);
		if (peers != NULL)
			return (*peers->clock);
	}
	return (0);
}

size_t
smlm_snapshot(const smlm_engine_t *e, void *buffer, size_t bytes)
{
	const uint32_t apps = smlm_engine_apps(e);
	writer_t w = { .bytes = buffer, .size = bytes };
	smlm_app_health_t health;
	uint8_t *first, *at;

	if (bytes < SMLM_SNAPSHOT_ENGINE_SIZE ||
	    smlm_engine_overlaps(e, buffer, bytes))
		return (0);
	first = next_record(&w, SMLM_SNAPSHOT_ENGINE_SIZE);
	/* Until the rest is written, what lies here is no snapshot. */
	smlm_snapshot_put_le(first, 0, SMLM_SNAPSHOT_ENGINE_KIND_SIZE);
	for (smlm_app_id_t app = { .number = 1 }; app.number <= apps;
	    app.number++) {
		if (!smlm_health_app(e, app, &health))
			continue;
		at = next_record(&w, SMLM_SNAPSHOT_APP_SIZE);
		if (at != NULL)
			write_app(e, app, &health, at);
		for (uint32_t i = 0; i < health.processes; i++) {
			at = next_record(&w, SMLM_SNAPSHOT_PROCESS_SIZE);
			if (at != NULL)
				write_process(e, app,
				    smlm_engine_peers(e, app.number - 1), i,
				    at);
		}
	}
#ifdef SMLM_SNAPSHOT_SEED_CUT_UNSAID
	/* Seeded fault: a snapshot that was cut says that it is whole. */
	w.whole = (uint32_t)w.written;
#endif
	smlm_snapshot_put_engine(first, &(smlm_snapshot_engine_fields_t){
	    .kind = SMLM_SNAPSHOT_MARK | SMLM_SNAPSHOT_RECORD_KIND_ENGINE,
	    .format = SMLM_SNAPSHOT_FORMAT,
	    .instructions = SMLM_IMAGE_MINOR_VERSION,
	    .bytes = (uint32_t)w.written, .whole = w.whole,
	    .clock = clock_of(e, apps), .tick_hz = smlm_engine_tick_hz(e),
	    .apps = apps });
	seal(first, SMLM_SNAPSHOT_ENGINE_SIZE);
	return (w.written);
}
