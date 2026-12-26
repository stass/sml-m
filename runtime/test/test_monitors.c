/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Monitors: what tells a process that another has ended, once, how that one
 * ended, and what a monitor made too late says; a watcher that ends first, a
 * mailbox without room, an app that starts again, and the place of the news
 * among the messages of the process that ended.
 */

#include "defs.h"
#include "process_block.h"
#include "smlm_sched.h"
#include "timed_programs.h"

/*
 * The watcher's frame: the triples of its spawns, the pairs in which it makes
 * its monitors, the four slots of each receive, and where it makes a message.
 */
#define	SLOTS		64u
#define	SPAWN(n)	(3 * (n))
#define	WATCH(n)	(12 + 2 * (n))
#define	TAKEN(n)	(24 + 4 * (n))
#define	VIA		60u

/* The class that the watcher spawns, whose processes come behind it. */
#define	WORKER		1u
/* The slot whose process the watchers in later slots watch. */
#define	TARGET		2u
#define	REGISTRATIONS	20u
/* Of a worker whose cleanup is longer than a turn. */
#define	MANY		200u

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

#ifdef SMLM_TIMERS_COUNTED
smlm_timers_work_t smlm_timers_work;
#endif

static const smlm_app_id_t app = { .number = 1 };
static const uint32_t grants[] = { GRANT, 1, 7, 64 };

static void
watcher(program_t *p, uint32_t registrations)
{
	registering(p, SLOTS, registrations);
	p->classes[p->class_count - 1].stack_bytes = SLOTS * 4;
	p->classes[p->class_count - 1].mailbox_bytes = 64 + 4 * registrations;
}

/* The class of the last function is spawned, into count slots, with a word. */
static void
spawned(program_t *p, uint32_t count)
{
	smlm_class_t *c = &p->classes[p->class_count - 1];

	c->start = 0;
	c->slots = count;
	c->argument = WORD + 1;
	c->mailbox_bytes = 64 + 4 * c->registrations;
}

/*
 * A process that counts its argument down and then ends, by the fault or, for
 * 0, by a return; for the argument 0 it waits for a message first.
 */
static void
worker(program_t *p, uint32_t count, uint32_t registrations, uint32_t fault)
{
	smlm_label_t burn = smlm_asm_label(&p->code);

	registering(p, 8, registrations);
	spawned(p, count);
	smlm_op_jnz(&p->code, 0, burn);
	receive(p, 1);
	smlm_op_ret(&p->code, 0, 1);
	smlm_asm_place(&p->code, burn);
	smlm_op_addoi(&p->code, 0, 0, UINT16_MAX);
	smlm_op_jnz(&p->code, 0, burn);
	if (fault != 0)
		smlm_op_fault(&p->code, fault);
	else
		smlm_op_ret(&p->code, 0, 1);
}

/* Spawn n of the watcher, of class, with the word value. */
static void
spawn(program_t *p, uint32_t n, uint32_t class_index, uint32_t value)
{
	word_in(p, SPAWN(n), class_index);
	word_in(p, VIA, value);
	smlm_op_spawn(&p->code, SPAWN(n), VIA, WORD);
}

/*
 * Monitor n of the watcher, on the address in the pair at, with the word
 * value.
 */
static void
monitor(program_t *p, uint32_t n, uint32_t at, uint32_t value)
{
	smlm_op_mov(&p->code, WATCH(n), at);
	smlm_op_mov(&p->code, WATCH(n) + 1, at + 1);
	word_in(p, VIA, value);
	smlm_op_monitor(&p->code, WATCH(n), VIA, WORD);
}

/* Monitor n of the watcher, on any two words. */
static void
monitor_words(program_t *p, uint32_t n, uint32_t slot, uint32_t generation,
    uint32_t value)
{
	word_in(p, WATCH(n), slot);
	word_in(p, WATCH(n) + 1, generation);
	word_in(p, VIA, value);
	smlm_op_monitor(&p->code, WATCH(n), VIA, WORD);
}

/*
 * Whether receive n of the process in slot took the message value of its
 * monitor m, of an end of the kind.
 */
static bool
told_in(const host_t *h, uint32_t slot, uint32_t n, uint32_t value,
    uint32_t ended, uint32_t m)
{
	const uint32_t *frame = frame_of(h, slot);
	const uint32_t want[] = { value, SMLM_ISA_ORIGIN_KIND_MONITOR, ended,
	    frame[WATCH(m)] };

	return (memcmp(&frame[TAKEN(n)], want, sizeof(want)) == 0);
}

static bool
told(const host_t *h, uint32_t n, uint32_t value, uint32_t ended, uint32_t m)
{
	return (told_in(h, 0, n, value, ended, m));
}

/* Whether receive n took the message value of a process. */
static bool
heard(const host_t *h, uint32_t n, uint32_t value)
{
	const uint32_t want[] = { value, SMLM_ISA_ORIGIN_KIND_PEER, 0, 0 };

	return (memcmp(&frame_of(h, 0)[TAKEN(n)], want, sizeof(want)) == 0);
}

/* Whether receive n has taken nothing. */
static bool
nothing(const host_t *h, uint32_t n)
{
	static const uint32_t none[4];

	return (memcmp(&frame_of(h, 0)[TAKEN(n)], none, sizeof(none)) == 0);
}

/*
 * The news of an end arrives once, says how the process ended, and carries the
 * message and the token of its monitor, whatever registration slot holds that.
 */
static void
test_told(smlm_unit_t *unit)
{
	static const uint32_t before[] = { 0, 7, 8, REGISTRATIONS - 1 };

	for (uint32_t fault = 0; fault <= SMLM_ISA_FAULT_BAD_MESSAGE; fault++)
	for (uint32_t i = 0; i < COUNT(grants); i++) {
		program_t p = { .code.size = 0 };
		uint32_t spent = 0;
		host_t h;

		watcher(&p, REGISTRATIONS);
		for (uint32_t n = 0; n < before[i]; n++)
			smlm_op_expect(&p.code, TAKEN(4));
		spawn(&p, 0, WORKER, 50);
		monitor(&p, 0, SPAWN(0) + 1, 77);
		receive(&p, TAKEN(0));
		receive(&p, TAKEN(1));
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 1, 1, fault);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_out(unit, &h, 0, grants[i], &spent);
		SMLM_CHECK(unit, told(&h, 0, 77, fault, 0));
		SMLM_CHECK(unit, nothing(&h, 1) && !returned(&h, 0));
		host_close(&h);
	}
}

/* Watches the process in slot TARGET, with the word value, and takes two. */
static void
target_watcher(program_t *p, uint32_t value)
{
	monitor_words(p, 0, TARGET, 0, value);
	receive(p, TAKEN(0));
	receive(p, TAKEN(1));
	smlm_op_ret(&p->code, 0, 1);
}

/*
 * Watchers in slots 1, 3 and 4, of the process between them, which has no
 * mailbox: each is told and runs.  Slot 0 has six registrations, slot 1 three
 * and the last two two each, so the first unit of the search ends within slot
 * 1 and the second begins there and visits all three.  A unit looks up each
 * process that it visits once, in a search by halves of the five slots.
 */
static void
test_later_watchers(smlm_unit_t *unit)
{
	static const uint32_t values[][2] = { { 1, 70 }, { 3, 71 }, { 4, 71 } };

	for (uint32_t i = 0; i < COUNT(grants); i++) {
		program_t p = { .code.size = 0 };
		uint32_t spent = 0;
		smlm_label_t burn;
		host_t h;

		watcher(&p, 6);
		receive(&p, TAKEN(0));
		smlm_op_ret(&p.code, 0, 1);
		watcher(&p, 3);
		smlm_op_expect(&p.code, TAKEN(4));
		target_watcher(&p, values[0][1]);
		/* The class in slot TARGET. */
		function(&p, 8, UINT32_MAX, 0);
		word_in(&p, 0, 400);
		burn = smlm_asm_label(&p.code);
		smlm_asm_place(&p.code, burn);
		smlm_op_addoi(&p.code, 0, 0, UINT16_MAX);
		smlm_op_jnz(&p.code, 0, burn);
		smlm_op_ret(&p.code, 0, 1);
		watcher(&p, 2);
		p.classes[p.class_count - 1].start = 2;
		p.classes[p.class_count - 1].slots = 2;
		target_watcher(&p, values[1][1]);
		host_open(unit, &h, &p, TICK_HZ, 0);
#ifdef SMLM_TIMERS_COUNTED
		smlm_timers_work = (smlm_timers_work_t){ 0 };
#endif
		(void)run_out(unit, &h, 0, grants[i], &spent);
#ifdef SMLM_TIMERS_COUNTED
		/* Two visits and three, of three looks at most. */
		SMLM_CHECK(unit, smlm_timers_work.probes >= 5 &&
		    smlm_timers_work.probes <= 5 * 3);
#endif
		for (uint32_t n = 0; n < COUNT(values); n++) {
			const uint32_t slot = values[n][0];

			SMLM_CHECK(unit, told_in(&h, slot, 0, values[n][1],
			    SMLM_ISA_END_KIND_RETURNED, 0));
			SMLM_CHECK_EQ(unit,
			    frame_of(&h, slot)[TAKEN(1) + 1], 0);
		}
		SMLM_CHECK(unit, nothing(&h, 0));
		host_close(&h);
	}
}

/*
 * A monitor made after its process has worked for a while: that one lives, or
 * its cleanup has yet to search for monitors, or it has other units left, or
 * none.  The first says how the process ended, and the others that it had,
 * once, though the search comes to the monitor afterward: its registration
 * stands behind a hundred others.  The clock stands at the address of the
 * process, read as a number.
 */
static void
test_after_end(smlm_unit_t *unit)
{
	enum { LIVES, SEARCHES, OWES, OVER, CASES };
	uint32_t seen[CASES] = { 0 };

	for (uint32_t turns = 2; turns <= 6; turns += 4)
	for (uint32_t loops = 1; loops < SMLM_ISA_TURN_SIZE; loops += 5) {
		program_t p = { .code.size = 0 };
		smlm_result_t r = { .reason = SMLM_RUN_GRANT, .needed = 1 };
		const smlm_process_slot_t *s;
		uint32_t when = CASES;
		host_t h;

		watcher(&p, MANY);
		for (uint32_t n = 0; n < 100; n++)
			smlm_op_expect(&p.code, TAKEN(4));
		spawn(&p, 0, WORKER, loops);
		for (uint32_t n = 0; n < turns; n++)
			smlm_op_yield(&p.code);
		monitor(&p, 0, SPAWN(0) + 1, 77);
		/* The search passes while the message waits. */
		for (uint32_t n = 0; n < 6; n++)
			smlm_op_yield(&p.code);
		receive(&p, TAKEN(0));
		receive(&p, TAKEN(1));
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 1, MANY, SMLM_ISA_FAULT_BOUNDS);
		host_open(unit, &h, &p, TICK_HZ, 0);
		h.clock = 1;
		s = &smlm_engine_peers(h.e, 0)->slots[1];
		while (r.reason == SMLM_RUN_GRANT) {
			/* The token takes the place of the slot, which is 1. */
			if (frame_of(&h, 0)[WATCH(0)] <= 1)
				when = s->process != NULL ? LIVES :
				    s->cleanup == 0 ? OVER :
				    s->cleanup > SMLM_CLEANUP_RING + MANY ?
				    SEARCHES : OWES;
			r = smlm_run(h.e, r.needed > 1 ? r.needed : 1,
			    SMLM_NEVER);
		}
		SMLM_CHECK(unit, r.reason == SMLM_RUN_IDLE);
		seen[when]++;
		SMLM_CHECK(unit, told(&h, 0, 77, when == LIVES ?
		    SMLM_ISA_END_KIND_BOUNDS : SMLM_ISA_END_KIND_ALREADY_ENDED,
		    0));
		SMLM_CHECK(unit, nothing(&h, 1) && !returned(&h, 0));
		host_close(&h);
	}
	SMLM_CHECK(unit, seen[LIVES] != 0 && seen[SEARCHES] != 0 &&
	    seen[OWES] != 0 && seen[OVER] != 0);
}

/*
 * Words that are no address of a live process: a slot past the app's, a
 * generation that the slot has had, and one that it has yet to have.  Each is
 * told at once, and the ends of the slot's next two processes tell nothing
 * more.
 */
static void
test_no_later_process(smlm_unit_t *unit)
{
	static const uint32_t words[][2] = { { 2, 0 }, { UINT32_MAX, 0 },
	    { UINT32_MAX, UINT32_MAX }, { 1, 0 }, { 1, 1 }, { 1, 2 },
	    { 0, 1 } };

	for (uint32_t i = 0; i < COUNT(words); i++) {
		program_t p = { .code.size = 0 };
		uint32_t spent = 0;
		host_t h;

		watcher(&p, REGISTRATIONS);
		spawn(&p, 0, WORKER, 1);
		for (uint32_t n = 0; n < 3; n++)
			smlm_op_yield(&p.code);
		monitor_words(&p, 0, words[i][0], words[i][1], 77);
		receive(&p, TAKEN(0));
		for (uint32_t n = 1; n < 3; n++) {
			spawn(&p, n, WORKER, 1);
			smlm_op_yield(&p.code);
			smlm_op_yield(&p.code);
		}
		receive(&p, TAKEN(1));
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 1, 1, 0);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK_EQ(unit, frame_of(&h, 0)[SPAWN(2) + 2], 2);
		SMLM_CHECK_EQ(unit,
		    smlm_engine_peers(h.e, 0)->slots[1].generation, 3);
		SMLM_CHECK(unit, told(&h, 0, 77,
		    SMLM_ISA_END_KIND_ALREADY_ENDED, 0));
		SMLM_CHECK(unit, nothing(&h, 1) && !returned(&h, 0));
		host_close(&h);
	}
}

/*
 * Three monitors, two on one process and one on another that lives: the end of
 * the first is told twice, in the order in which the monitors were made, and
 * the other's not until it comes.
 */
static void
test_each_its_own(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	uint32_t spent = 0;
	host_t h;

	watcher(&p, 3);
	spawn(&p, 0, WORKER, 0);
	spawn(&p, 1, WORKER, 40);
	monitor(&p, 0, SPAWN(0) + 1, 70);
	monitor(&p, 1, SPAWN(1) + 1, 71);
	monitor(&p, 2, SPAWN(1) + 1, 72);
	receive(&p, TAKEN(0));
	receive(&p, TAKEN(1));
	/* The first returns at a message. */
	word_in(&p, VIA, 5);
	smlm_op_send(&p.code, SPAWN(0) + 1, VIA, WORD);
	receive(&p, TAKEN(2));
	receive(&p, TAKEN(3));
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 2, 1, 0);
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, told(&h, 0, 71, SMLM_ISA_END_KIND_RETURNED, 1));
	SMLM_CHECK(unit, told(&h, 1, 72, SMLM_ISA_END_KIND_RETURNED, 2));
	SMLM_CHECK(unit, told(&h, 2, 70, SMLM_ISA_END_KIND_RETURNED, 0));
	SMLM_CHECK(unit, nothing(&h, 3));
	host_close(&h);
}

/*
 * A canceled monitor tells nothing: canceled while it waits, and once its
 * message does.  The slot is free again, and one more registration than the
 * class has is the watcher's fault, with nothing written.
 */
static void
test_canceled(smlm_unit_t *unit)
{
	for (uint32_t fired = 0; fired < 2; fired++) {
		program_t p = { .code.size = 0 };
		host_t h;

		watcher(&p, 1);
		spawn(&p, 0, WORKER, 40);
		monitor(&p, 0, SPAWN(0) + 1, 77);
		if (fired != 0)
			sleep_past(&p, 5);
		smlm_op_cancel(&p.code, WATCH(0));
		if (fired == 0)
			sleep_past(&p, 5);
		spawn(&p, 1, WORKER, 40);
		monitor(&p, 1, SPAWN(1) + 1, 78);
		receive(&p, TAKEN(0));
		monitor(&p, 2, SPAWN(1) + 1, 79);
		word_in(&p, VIA + 1, 1);
		monitor(&p, 3, SPAWN(1) + 1, 80);
		word_in(&p, VIA + 1, 2);
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 1, 1, SMLM_ISA_FAULT_BOUNDS);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_through(unit, &h, 0, 0, GRANT);
		SMLM_CHECK(unit, told(&h, 0, 78, SMLM_ISA_END_KIND_BOUNDS, 1));
		SMLM_CHECK(unit, faulted(&h, 0, SMLM_ISA_FAULT_QUOTA));
		SMLM_CHECK_EQ(unit, frame_of(&h, 0)[VIA + 1], 1);
		SMLM_CHECK_EQ(unit, frame_of(&h, 0)[WATCH(3)], 1);
		host_close(&h);
	}
}

/*
 * A watcher that ends before the process that it watches is told nothing,
 * whether its own cleanup is owed or done, and leaves its slot's next process
 * nothing: that one takes the message of its own, and no other.  A process
 * that watches itself is not told either.
 */
static void
test_watcher_ends_first(smlm_unit_t *unit)
{
	uint32_t owed = 0;

	for (uint32_t loops = 1; loops < 120; loops += 3) {
		program_t p = { .code.size = 0 };
		smlm_result_t r = { .reason = SMLM_RUN_GRANT, .needed = 1 };
		const smlm_process_slot_t *s;
		smlm_process_health_t health;
		bool lived = true, first = false;
		host_t h;

		watcher(&p, 1);
		/* The watched has slot 1, and the watcher, of class 2, slot 2. */
		spawn(&p, 0, 1, 10 * loops);
		spawn(&p, 1, 2, 1);
		sleep_past(&p, 5);
		spawn(&p, 2, 2, 0);
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 1, 1, 0);
		{
			smlm_label_t watch = smlm_asm_label(&p.code);

			registering(&p, 8, MANY);
			spawned(&p, 1);
			smlm_op_jnz(&p.code, 0, watch);
			receive(&p, 1);
			smlm_op_ret(&p.code, 0, 1);
			smlm_asm_place(&p.code, watch);
			word_in(&p, 1, 1);
			word_in(&p, 2, 0);
			smlm_op_monitor(&p.code, 1, 0, WORD);
			word_in(&p, 1, 2);
			word_in(&p, 2, 0);
			smlm_op_monitor(&p.code, 1, 0, WORD);
			smlm_op_ret(&p.code, 0, 1);
		}
		host_open(unit, &h, &p, TICK_HZ, 0);
		s = smlm_engine_peers(h.e, 0)->slots;
		while (r.reason == SMLM_RUN_GRANT) {
			r = smlm_run(h.e, r.needed > 1 ? r.needed : 1,
			    SMLM_NEVER);
			owed += lived && s[1].generation == 1 &&
			    s[2].generation == 1 && s[2].cleanup != 0;
			first |= lived && s[1].generation == 0 &&
			    s[2].generation == 1;
			lived = s[1].generation == 0;
		}
		/* Where the watched ended first, the news waited there. */
		SMLM_CHECK(unit, smlm_health_process(h.e, app, 2, &health) &&
		    health.discarded == !first);
		SMLM_CHECK(unit, s[1].cleanup == 0 && s[2].cleanup == 0);
		(void)run_through(unit, &h, 0, 0, GRANT);
		SMLM_CHECK_EQ(unit, s[2].generation, 1);
		SMLM_CHECK(unit, s[2].process != NULL &&
		    smlm_mailbox_empty(&s[2].inbox->mailbox));
		host_close(&h);
	}
	/* The process ended while the cleanup of its watcher was owed. */
	SMLM_CHECK(unit, owed > 4);
}

/*
 * A mailbox that has no room for another message has it for the news of an
 * end, which comes behind the messages that wait.
 */
static void
test_full_mailbox(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	smlm_label_t fill = smlm_asm_label(&p.code);
	smlm_label_t filled = smlm_asm_label(&p.code);
	smlm_label_t take = smlm_asm_label(&p.code);
	uint32_t spent = 0;
	host_t h;

	watcher(&p, 1);
	spawn(&p, 0, WORKER, 200);
	monitor(&p, 0, SPAWN(0) + 1, 77);
	word_in(&p, TAKEN(5), 0);
	smlm_asm_place(&p.code, fill);
	smlm_op_self(&p.code, WATCH(2));
	word_in(&p, VIA, 5);
	smlm_op_send(&p.code, WATCH(2), VIA, WORD);
	smlm_op_jnz(&p.code, WATCH(2), filled);
	smlm_op_addoi(&p.code, TAKEN(5), TAKEN(5), 1);
	smlm_op_jmp(&p.code, fill);
	smlm_asm_place(&p.code, filled);
	sleep_past(&p, 5);
	smlm_asm_place(&p.code, take);
	receive(&p, TAKEN(0));
	smlm_op_addoi(&p.code, TAKEN(5), TAKEN(5), UINT16_MAX);
	smlm_op_jnz(&p.code, TAKEN(5), take);
	receive(&p, TAKEN(1));
	receive(&p, TAKEN(2));
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 1, 1, 0);
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, frame_of(&h, 0)[TAKEN(5)] > 2);
	SMLM_CHECK_EQ(unit, frame_of(&h, 0)[WATCH(2)],
	    SMLM_ISA_SEND_OUTCOME_FULL);
	(void)run_through(unit, &h, 6, 0, GRANT);
	SMLM_CHECK(unit, heard(&h, 0, 5));
	SMLM_CHECK(unit, told(&h, 1, 77, SMLM_ISA_END_KIND_RETURNED, 0));
	SMLM_CHECK(unit, nothing(&h, 2) && !returned(&h, 0));
	host_close(&h);
}

/*
 * The last message of a process comes before the news of its end, but where
 * the monitor has the slot of a canceled registration whose marker is still in
 * the ring: then the news stands at that marker's place, ahead of the message.
 */
static void
test_last_message(smlm_unit_t *unit)
{
	for (uint32_t marked = 0; marked < 2; marked++) {
		program_t p = { .code.size = 0 };
		host_t h;

		watcher(&p, 1);
		if (marked != 0) {
			timer(&p, TAKEN(4), VIA, 1, false, 9);
			sleep_past(&p, 5);
			smlm_op_cancel(&p.code, TAKEN(4));
		}
		spawn(&p, 0, WORKER, 6);
		monitor(&p, 0, SPAWN(0) + 1, 77);
		sleep_past(&p, 5);
		receive(&p, TAKEN(0));
		receive(&p, TAKEN(1));
		receive(&p, TAKEN(2));
		smlm_op_ret(&p.code, 0, 1);
		registering(&p, 8, 1);
		spawned(&p, 1);
		word_in(&p, 1, 0);
		word_in(&p, 2, 0);
		smlm_op_send(&p.code, 1, 0, WORD);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_through(unit, &h, 0, 0, GRANT);
		SMLM_CHECK(unit, heard(&h, marked, 6));
		SMLM_CHECK(unit, told(&h, 1 - marked, 77,
		    SMLM_ISA_END_KIND_RETURNED, 0));
		SMLM_CHECK(unit, nothing(&h, 2) && !returned(&h, 0));
		host_close(&h);
	}
}

/*
 * An app that starts again has no monitor of its earlier life.  The first
 * watcher faults with one that waits and one whose message does; the second is
 * told of the end of its own process, and of nothing else.
 */
static void
test_app_restarts(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	smlm_label_t second = smlm_asm_label(&p.code);
	host_t h;

	watcher(&p, REGISTRATIONS);
	spawn(&p, 0, WORKER, 0);
	spawn(&p, 1, WORKER, 40);
	monitor(&p, 0, SPAWN(0) + 1, 70);
	monitor(&p, 1, SPAWN(1) + 1, 71);
	smlm_op_self(&p.code, WATCH(4));
	smlm_op_jnz(&p.code, WATCH(4) + 1, second);
	sleep_past(&p, 5);
	smlm_op_fault(&p.code, SMLM_ISA_FAULT_BOUNDS);
	smlm_asm_place(&p.code, second);
	receive(&p, TAKEN(0));
	receive(&p, TAKEN(1));
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 2, MANY, 0);
	p.restarts[p.restart_count++] = (smlm_restart_t){ .class_index = 0,
	    .on_fault = SMLM_IMAGE_FAULT_POLICY_RESTART_APP,
	    .on_exit = SMLM_IMAGE_EXIT_POLICY_STOP, .limit = 1,
	    .window_ms = 1000 };
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_through(unit, &h, 0, 0, GRANT);
	SMLM_CHECK_EQ(unit, smlm_engine_peers(h.e, 0)->slots[0].generation, 1);
	SMLM_CHECK(unit, told(&h, 0, 71, SMLM_ISA_END_KIND_RETURNED, 1));
	SMLM_CHECK(unit, nothing(&h, 1) && !returned(&h, 0));
	/* Its registration slots were free: it has the first two. */
	SMLM_CHECK_EQ(unit, frame_of(&h, 0)[WATCH(0)] % 32, 0);
	SMLM_CHECK_EQ(unit, frame_of(&h, 0)[WATCH(1)] % 32, 1);
	host_close(&h);
}

/*
 * The units that a cleanup owes: one for each SMLM_SCHED_CLEANUP_WATCHES
 * registration slots of the app, whosever they are, before those that a
 * process owes for its own.
 */
static void
test_units(smlm_unit_t *unit)
{
	static const uint32_t rows[][2] = { { 0, 0 }, { 1, 0 }, { 5, 1 },
	    { 6, 1 }, { 0, 5 }, { 40, 13 } };

	for (uint32_t i = 0; i < COUNT(rows); i++) {
		const uint32_t all = rows[i][0] + 3 * rows[i][1];
		program_t p = { .code.size = 0 };
		smlm_result_t r = { .reason = SMLM_RUN_GRANT, .needed = 1 };
		const smlm_process_slot_t *s;
		host_t h;

		watcher(&p, rows[i][0]);
		spawn(&p, 0, WORKER, 1);
		receive(&p, TAKEN(0));
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 3, rows[i][1], 0);
		host_open(unit, &h, &p, TICK_HZ, 0);
		s = &smlm_engine_peers(h.e, 0)->slots[1];
		while (s->generation == 0 && r.reason == SMLM_RUN_GRANT)
			r = smlm_run(h.e, r.needed > 1 ? r.needed : 1,
			    SMLM_NEVER);
		SMLM_CHECK_EQ(unit, s->cleanup, SMLM_CLEANUP_RING + rows[i][1] +
		    (all + SMLM_SCHED_CLEANUP_WATCHES - 1) /
		    SMLM_SCHED_CLEANUP_WATCHES);
		host_close(&h);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_told),
	SMLM_UNIT_CASE(test_later_watchers),
	SMLM_UNIT_CASE(test_after_end),
	SMLM_UNIT_CASE(test_no_later_process),
	SMLM_UNIT_CASE(test_each_its_own),
	SMLM_UNIT_CASE(test_canceled),
	SMLM_UNIT_CASE(test_watcher_ends_first),
	SMLM_UNIT_CASE(test_full_mailbox),
	SMLM_UNIT_CASE(test_last_message),
	SMLM_UNIT_CASE(test_app_restarts),
	SMLM_UNIT_CASE(test_units),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
