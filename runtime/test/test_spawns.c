/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Processes that a program starts: the slot that a spawn takes and what it
 * answers, the turns that it gives up while that slot is cleaned up, the
 * argument in the new process, and the slots that an end and a halt give back.
 */

#include "defs.h"
#include "process_block.h"
#include "smlm_sched.h"
#include "smlm_trace.h"
#include "timed_programs.h"
#include "trace_reader.h"

/* The spawner's frame: the triples of its spawns, and where it makes others. */
#define	SLOTS		40u
#define	TRIPLE(n)	(3 * (n))
#define	ARGUMENT	31u

/*
 * The class that most programs here spawn, and the registrations of a process:
 * their cleanup is longer than a turn, so a spawn can wait for several.
 */
#define	WORKER		1u
#define	REGISTRATIONS	200u

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))

#ifdef SMLM_TIMERS_COUNTED
smlm_timers_work_t smlm_timers_work;
#endif

static const uint32_t grants[] = { GRANT, 1, 7, 64 };

static void
spawner(program_t *p)
{
	function(p, SLOTS, WORD, 64);
	p->classes[p->class_count - 1].stack_bytes = SLOTS * 4;
}

/* The class of the last function is spawned, into count slots. */
static void
spawned(program_t *p, uint32_t count, uint32_t descriptor)
{
	smlm_class_t *c = &p->classes[p->class_count - 1];

	c->start = 0;
	c->slots = count;
	c->argument = descriptor + 1;
	/* The ring holds the largest argument too. */
	if (descriptor == BYTES)
		c->mailbox_bytes = 128;
}

/* A process that keeps its argument and returns at its first message. */
static void
keeper(program_t *p, uint32_t count)
{
	function(p, 8, WORD, 128);
	spawned(p, count, WORD);
	receive(p, 1);
	smlm_op_ret(&p->code, 0, 1);
}

/*
 * A process that counts its argument down and returns, or for 0 returns at its
 * first message; its cleanup has a unit for each of REGISTRATIONS.
 */
static void
worker(program_t *p, uint32_t count)
{
	smlm_label_t burn = smlm_asm_label(&p->code);

	registering(p, 8, REGISTRATIONS);
	spawned(p, count, WORD);
	p->classes[p->class_count - 1].mailbox_bytes = 64 + 4 * REGISTRATIONS;
	smlm_op_jnz(&p->code, 0, burn);
	receive(p, 1);
	smlm_op_ret(&p->code, 0, 1);
	smlm_asm_place(&p->code, burn);
	smlm_op_addoi(&p->code, 0, 0, UINT16_MAX);
	smlm_op_jnz(&p->code, 0, burn);
	smlm_op_ret(&p->code, 0, 1);
}

/* A spawn of class with the word value, whose answer is in the triple at. */
static void
spawn(program_t *p, uint32_t at, uint32_t class_index, uint32_t value)
{
	word_in(p, at, class_index);
	word_in(p, ARGUMENT, value);
	smlm_op_spawn(&p->code, at, ARGUMENT, WORD);
}

static bool
answered(const host_t *h, uint32_t n, smlm_isa_spawn_outcome_t outcome,
    uint32_t slot, uint32_t generation)
{
	const uint32_t want[] = { outcome, slot, generation };

	return (memcmp(&frame_of(h, 0)[TRIPLE(n)], want, sizeof(want)) == 0);
}

/*
 * Five spawns into a class of four slots.  A send to the first address, in the
 * spawner's next step, is taken by the first receive of the process there,
 * whose argument is in its frame already.
 */
static void
test_spawn(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(grants); i++) {
		program_t p = { .code.size = 0 };
		uint32_t spent = 0;
		host_t h;

		spawner(&p);
		for (uint32_t n = 0; n < 5; n++)
			spawn(&p, TRIPLE(n), WORKER, 100 + n);
		smlm_op_mov(&p.code, 20, 1);
		smlm_op_mov(&p.code, 21, 2);
		word_in(&p, 22, 9);
		smlm_op_send(&p.code, 20, 22, WORD);
		smlm_op_ret(&p.code, 0, 1);
		keeper(&p, 4);
		host_open(unit, &h, &p, TICK_HZ, 0);
		SMLM_CHECK_EQ(unit, smlm_engine_processes(h.e, 0), 1);
		(void)run_out(unit, &h, 0, grants[i], &spent);
		for (uint32_t n = 0; n < 4; n++) {
			SMLM_CHECK(unit, answered(&h, n,
			    SMLM_ISA_SPAWN_OUTCOME_STARTED, n + 1, 0));
			SMLM_CHECK_EQ(unit, frame_of(&h, n + 1)[0], 100 + n);
		}
		SMLM_CHECK(unit, answered(&h, 4, SMLM_ISA_SPAWN_OUTCOME_NO_SLOT,
		    0, 0));
		SMLM_CHECK_EQ(unit, smlm_engine_processes(h.e, 0), 5);
		SMLM_CHECK(unit, returned(&h, 0) && returned(&h, 1) &&
		    !returned(&h, 2));
		SMLM_CHECK(unit, holds(&h, 1, (const uint32_t[]){ 100, 9,
		    SMLM_ISA_ORIGIN_KIND_PEER, 0, 0 }, 5));
		host_close(&h);
	}
}

/*
 * Runs h, whose app starts one process, to its end, and looks after each unit,
 * before a process that a spawn began could decode what is no argument of its.
 */
static void
begins_none(smlm_unit_t *unit, host_t *h)
{
	smlm_result_t r = { .needed = 1 };

	do {
		r = smlm_run(h->e, r.needed > 1 ? r.needed : 1, SMLM_NEVER);
		SMLM_CHECK_EQ(unit, smlm_engine_processes(h->e, 0), 1);
	} while (r.reason == SMLM_RUN_GRANT);
}

/*
 * What a spawn is refused for, in its order: a number of no spawned class or the
 * descriptor of another argument, by the fault of the spawner; then the size of
 * the argument, whatever slot is free; then the slots.
 */
static void
test_refused(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	class_index;
		uint32_t	descriptor;
		uint32_t	slot;		/* 0 for BadMessage */
	} rows[] = {
		{ 0, WORD, 0 }, { 4, WORD, 0 }, { UINT32_MAX, WORD, 0 },
		{ 1, BYTES, 0 }, { 3, WORD, 0 }, { 1, WORD, 1 }, { 2, WORD, 2 },
		{ 3, BYTES, 3 },
	};
	uint32_t spent = 0;
	host_t h;

	for (uint32_t i = 0; i < COUNT(rows); i++) {
		program_t p = { .code.size = 0 };

		spawner(&p);
		zeros_in(&p, 8);
		word_in(&p, 9, rows[i].class_index);
		smlm_op_spawn(&p.code, 9, 0, rows[i].descriptor);
		smlm_op_ret(&p.code, 0, 1);
		keeper(&p, 1);
		keeper(&p, 1);
		keeper(&p, 1);
		spawned(&p, 1, BYTES);
		host_open(unit, &h, &p, TICK_HZ, 0);
		if (rows[i].slot == 0) {
			begins_none(unit, &h);
			SMLM_CHECK(unit, faulted(&h, 0,
			    SMLM_ISA_FAULT_BAD_MESSAGE));
		} else {
			(void)run_out(unit, &h, 0, GRANT, &spent);
			SMLM_CHECK(unit, answered(&h, 3,
			    SMLM_ISA_SPAWN_OUTCOME_STARTED, rows[i].slot, 0));
		}
		host_close(&h);
	}
}

/* Where the program below says that a spawn that is refused comes next. */
#define	MARK	30u

/* What the ring of each slot is, words of it at most, and what it holds. */
typedef struct {
	smlm_mailbox_t	mailbox[3];
	uint32_t	words[3][64];
} rings_t;

static void
rings_of(smlm_unit_t *unit, const host_t *h, rings_t *rings)
{
	const smlm_mailbox_t *m;

	memset(rings, 0, sizeof(*rings));
	SMLM_CHECK_EQ(unit, smlm_engine_slots(h->e, 0), 3);
	for (uint32_t i = 0; i < 3; i++) {
		m = &smlm_engine_peers(h->e, 0)->slots[i].inbox->mailbox;
		SMLM_CHECK(unit, m->words <= COUNT(rings->words[i]));
		rings->mailbox[i] = *m;
		memcpy(rings->words[i], m->ring, m->words * sizeof(uint32_t));
	}
}

/*
 * A spawn that is refused, for no slot, for the size of the argument or for its
 * descriptor, leaves every ring of the app as it was: its spawner's, that of a
 * process of the class with a message that waits, and that of an empty slot.
 */
static void
test_refused_leaves_rings(smlm_unit_t *unit)
{
	static const struct {
		uint32_t	class_index;
		uint32_t	descriptor;
		uint32_t	outcome;	/* STARTED for the fault */
	} rows[] = {
		{ 1, WORD, SMLM_ISA_SPAWN_OUTCOME_NO_SLOT },
		{ 2, BYTES, SMLM_ISA_SPAWN_OUTCOME_TOO_LARGE },
		{ 2, WORD, SMLM_ISA_SPAWN_OUTCOME_STARTED },
	};

	for (uint32_t i = 0; i < COUNT(rows); i++) {
		program_t p = { .code.size = 0 };
		smlm_result_t r = { .reason = SMLM_RUN_GRANT, .needed = 1 };
		static rings_t before, after;
		host_t h;

		spawner(&p);
		spawn(&p, TRIPLE(2), 1, 5);
		smlm_op_yield(&p.code);
		smlm_op_yield(&p.code);
		smlm_op_mov(&p.code, 20, TRIPLE(2) + 1);
		smlm_op_mov(&p.code, 21, TRIPLE(2) + 2);
		word_in(&p, 22, 9);
		smlm_op_send(&p.code, 20, 22, WORD);
		zeros_in(&p, 2 * SMLM_EXCHANGE_LIMIT);
		word_in(&p, TRIPLE(3), rows[i].class_index);
		word_in(&p, MARK, 1);
		smlm_op_spawn(&p.code, TRIPLE(3), 0, rows[i].descriptor);
		smlm_op_ret(&p.code, 0, 1);
		p.classes[0].heap_space_bytes = 4096;
		function(&p, 8, WORD, 128);
		spawned(&p, 1, WORD);
		sleep_past(&p, 5);
		smlm_op_ret(&p.code, 0, 1);
		function(&p, 8, WORD, 64);
		spawned(&p, 1, BYTES);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		while (frame_of(&h, 0)[MARK] == 0 && r.reason == SMLM_RUN_GRANT)
			r = smlm_run(h.e, r.needed > 1 ? r.needed : 1,
			    SMLM_NEVER);
		rings_of(unit, &h, &before);
		SMLM_CHECK(unit, before.mailbox[1].messages != 0);
		while (r.reason == SMLM_RUN_GRANT)
			r = smlm_run(h.e, r.needed > 1 ? r.needed : 1,
			    SMLM_NEVER);
		if (rows[i].outcome == SMLM_ISA_SPAWN_OUTCOME_STARTED)
			SMLM_CHECK(unit, faulted(&h, 0,
			    SMLM_ISA_FAULT_BAD_MESSAGE));
		else
			SMLM_CHECK(unit, returned(&h, 0) && answered(&h, 3,
			    (smlm_isa_spawn_outcome_t)rows[i].outcome, 0, 0));
		rings_of(unit, &h, &after);
		SMLM_CHECK(unit, memcmp(&after, &before, sizeof(after)) == 0);
		host_close(&h);
	}
}

static void
test_too_large(smlm_unit_t *unit)
{
	static const uint32_t bytes[] = { 8, 2 * SMLM_EXCHANGE_LIMIT, 8 };
	program_t p = { .code.size = 0 };
	uint32_t spent = 0;
	host_t h;

	spawner(&p);
	for (uint32_t n = 0; n < COUNT(bytes); n++) {
		zeros_in(&p, bytes[n]);
		word_in(&p, TRIPLE(n + 2), WORKER);
		smlm_op_spawn(&p.code, TRIPLE(n + 2), 0, BYTES);
	}
	smlm_op_ret(&p.code, 0, 1);
	keeper(&p, 1);
	spawned(&p, 1, BYTES);
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, answered(&h, 2, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1, 0));
	SMLM_CHECK(unit, answered(&h, 3, SMLM_ISA_SPAWN_OUTCOME_TOO_LARGE, 0,
	    0));
	SMLM_CHECK(unit, answered(&h, 4, SMLM_ISA_SPAWN_OUTCOME_NO_SLOT, 0, 0));
	host_close(&h);
}

/* What the test does at the look of a spawn that takes a slot in its cleanup. */
typedef enum {
	WATCH,			/* nothing */
	END_LOWER,		/* ends the process of a lower slot */
	STOP,			/* stops the app */
} deed_t;

/* What was seen of the spawn that follows three others. */
typedef struct {
	uint32_t	slot;	/* the lowest that could be taken at its look */
	uint32_t	units;	/* what that slot's cleanup owed, 0 if it was done */
	uint32_t	turns;	/* given up */
	uint32_t	spent;	/* by the whole run */
} seen_t;

/*
 * A program with processes in slots 1 and 3 of a class of four, and in slot 2
 * one that works for loops rounds and returns, spawns a fourth.
 */
static void
fourth_of(program_t *p, uint32_t loops)
{
	*p = (program_t){ .code.size = 0 };
	spawner(p);
	spawn(p, TRIPLE(0), WORKER, 0);
	spawn(p, TRIPLE(1), WORKER, loops);
	spawn(p, TRIPLE(2), WORKER, 0);
	for (uint32_t i = 0; i < 2; i++)
		smlm_op_yield(&p->code);
	spawn(p, TRIPLE(3), WORKER, 0);
	smlm_op_ret(&p->code, 0, 1);
	worker(p, 4);
}

/*
 * Runs h one unit at a time to its end and does deed at the look of its fourth
 * spawn, where that finds slot 2 in its cleanup: *seen is what it saw.
 */
static void
step_through(smlm_unit_t *unit, host_t *h, deed_t deed, seen_t *seen)
{
	const smlm_peers_t *peers = smlm_engine_peers(h->e, 0);
	const smlm_process_slot_t *s = peers->slots;
	uint32_t next = 1, cleanup;
	smlm_result_t r;
	bool live, waited;

	*seen = (seen_t){ .slot = 0 };
	do {
		live = s[2].process != NULL || s[2].generation == 0;
		waited = s[0].taken != 0;
		cleanup = s[2].cleanup;
		r = smlm_run(h->e, next, SMLM_NEVER);
		next = r.needed > 1 ? r.needed : 1;
		seen->spent += r.spent;
		if (seen->slot == 0 && (s[0].taken != 0 ||
		    frame_of(h, 0)[TRIPLE(3) + 1] != 0))
			seen->slot = live ? 4 : 2;
		if (seen->units == 0 && s[0].taken != 0) {
			SMLM_CHECK_EQ(unit, s[0].taken, 3);
			seen->units = s[2].cleanup;
			seen->turns = 1;
			if (deed == END_LOWER) {
				smlm_peers_end(peers, 1, (smlm_call_t){
				    .result = SMLM_ISA_RESULT_RETURNED });
				(void)smlm_sched_wake(peers->sched, 0, 1);
			} else if (deed == STOP) {
				SMLM_CHECK_EQ(unit, smlm_stop(h->e,
				    (smlm_app_id_t){ .number = 1 }), SMLM_OK);
			}
		} else if (waited && deed == WATCH && s[0].taken != 0 &&
		    r.spent != 0 && s[2].cleanup == cleanup) {
			/* A turn given up again is all that this unit was. */
			SMLM_CHECK_EQ(unit, r.spent, SMLM_ISA_SPAWN_WAIT);
			seen->turns++;
		}
	} while (r.reason == SMLM_RUN_GRANT && seen->spent < GRANT);
	SMLM_CHECK_EQ(unit, r.reason, SMLM_RUN_IDLE);
}

/*
 * The fourth spawn takes slot 2 from the end of the process there on, however
 * far its cleanup has come, and gives up its turn at most once for each unit that
 * is left; before that end it takes slot 4.  The run is the same in whole
 * grants.
 */
static void
test_lowest_slot(smlm_unit_t *unit)
{
	uint32_t waits = 0, later = 0, clean = 0, longest = 0, spent;
	program_t p;
	seen_t seen;
	host_t h;

	for (uint32_t loops = 1; loops < SMLM_ISA_TURN_SIZE; loops += 9) {
		fourth_of(&p, loops);
		host_open(unit, &h, &p, TICK_HZ, 0);
		h.clock = 0;
		step_through(unit, &h, WATCH, &seen);
		SMLM_CHECK(unit, answered(&h, 3, SMLM_ISA_SPAWN_OUTCOME_STARTED,
		    seen.slot, seen.slot == 2));
		SMLM_CHECK(unit, seen.turns <= seen.units);
		host_close(&h);
		waits += seen.units != 0;
		longest = seen.turns > longest ? seen.turns : longest;
		later += seen.slot == 4;
		clean += seen.slot == 2 && seen.units == 0;

		fourth_of(&p, loops);
		host_open(unit, &h, &p, TICK_HZ, 0);
		spent = 0;
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK(unit, answered(&h, 3, SMLM_ISA_SPAWN_OUTCOME_STARTED,
		    seen.slot, seen.slot == 2));
		SMLM_CHECK_EQ(unit, spent, seen.spent);
		host_close(&h);
	}
	/* The lengths of the work reach every state of the slot. */
	SMLM_CHECK(unit, waits > 2 && later > 0 && clean > 0);
	SMLM_CHECK(unit, longest > 1);
}

/* The program of a length of work whose fourth spawn waits, opened in h. */
static void
open_waiting(smlm_unit_t *unit, host_t *h, deed_t deed)
{
	program_t p;
	seen_t seen;

	for (uint32_t loops = 1; loops < SMLM_ISA_TURN_SIZE; loops += 9) {
		fourth_of(&p, loops);
		host_open(unit, h, &p, TICK_HZ, 0);
		h->clock = 0;
		step_through(unit, h, deed, &seen);
		if (seen.units > 1)
			return;
		host_close(h);
		fourth_of(&p, loops);
	}
	smlm_unit_fail(unit, __FILE__, __LINE__, "no spawn waits");
	host_open(unit, h, &p, TICK_HZ, 0);
}

/* A spawn keeps its slot though a lower one can be taken before it is clean. */
static void
test_slot_kept(smlm_unit_t *unit)
{
	host_t h;

	open_waiting(unit, &h, END_LOWER);
	SMLM_CHECK(unit, answered(&h, 3, SMLM_ISA_SPAWN_OUTCOME_STARTED, 2, 1));
	host_close(&h);
}

/* A halt while a spawn waits gives every slot back, the one it took too. */
static void
test_halted(smlm_unit_t *unit)
{
	const smlm_peers_t *peers;
	host_t h;

	open_waiting(unit, &h, STOP);
	peers = smlm_engine_peers(h.e, 0);
	SMLM_CHECK_EQ(unit, peers->slots[0].taken, 0);
	SMLM_CHECK_EQ(unit, peers->slots[2].cleanup, 0);
	for (uint32_t slot = 1; slot <= 4; slot++)
		SMLM_CHECK_EQ(unit, smlm_spawns_take(&peers->spawns,
		    &peers->spawns.classes[WORKER]), slot);
	SMLM_CHECK_EQ(unit, smlm_spawns_take(&peers->spawns,
	    &peers->spawns.classes[WORKER]), SMLM_SPAWNS_NO_SLOT);
	host_close(&h);
}

/*
 * A stop after any unit of a program that spawns with a long argument, in the
 * walk, in the cleanup of a slot and in the decode among them: the app is cleaned
 * up and each slot can be taken.
 */
static void
test_halted_anywhere(smlm_unit_t *unit)
{
	const smlm_peers_t *peers;
	uint32_t next, spent, decoding = 0;
	smlm_result_t r = { .reason = SMLM_RUN_GRANT };

	for (uint32_t units = 1; r.reason == SMLM_RUN_GRANT; units++) {
		program_t p = { .code.size = 0 };
		host_t h;

		spawner(&p);
		zeros_in(&p, SMLM_EXCHANGE_LIMIT - 8);
		for (uint32_t n = 2; n < 5; n++) {
			word_in(&p, TRIPLE(n), WORKER);
			smlm_op_spawn(&p.code, TRIPLE(n), 0, BYTES);
			smlm_op_yield(&p.code);
		}
		smlm_op_ret(&p.code, 0, 1);
		function(&p, 8, WORD, 64);
		spawned(&p, 2, BYTES);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		h.clock = 0;
		next = 1;
		for (uint32_t i = 0; i < units; i++) {
			r = smlm_run(h.e, next, SMLM_NEVER);
			next = r.needed > 1 ? r.needed : 1;
		}
		peers = smlm_engine_peers(h.e, 0);
		decoding += peers->slots[1].starting == SMLM_STARTING_ARGUMENT;
		SMLM_CHECK_EQ(unit, smlm_stop(h.e,
		    (smlm_app_id_t){ .number = 1 }), SMLM_OK);
		spent = 0;
		(void)run_out(unit, &h, 0, GRANT, &spent);
		for (uint32_t slot = 1; slot <= 3; slot++)
			SMLM_CHECK_EQ(unit, smlm_spawns_take(&peers->spawns,
			    &peers->spawns.classes[WORKER]), slot <= 2 ? slot :
			    SMLM_SPAWNS_NO_SLOT);
		host_close(&h);
	}
	/* The decode takes more than one step. */
	SMLM_CHECK(unit, decoding > 1);
}

/*
 * An app whose spawner faults starts again without the processes that it had
 * spawned, and spawns into every slot of the class.
 */
static void
test_app_restarts(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	smlm_process_health_t health;
	host_t h;

	spawner(&p);
	for (uint32_t n = 0; n < 5; n++)
		spawn(&p, TRIPLE(n), WORKER, 100 + n);
	sleep_past(&p, 5);
	smlm_op_fault(&p.code, SMLM_ISA_FAULT_BOUNDS);
	keeper(&p, 4);
	p.restarts[p.restart_count++] = (smlm_restart_t){ .class_index = 0,
	    .on_fault = SMLM_IMAGE_FAULT_POLICY_RESTART_APP,
	    .on_exit = SMLM_IMAGE_EXIT_POLICY_STOP, .limit = 1,
	    .window_ms = 1000 };
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_through(unit, &h, 0, 0, GRANT);
	/* The sleep used the first triple's slots. */
	for (uint32_t n = 1; n < 4; n++)
		SMLM_CHECK(unit, answered(&h, n, SMLM_ISA_SPAWN_OUTCOME_STARTED,
		    n + 1, 1));
	SMLM_CHECK(unit, answered(&h, 4, SMLM_ISA_SPAWN_OUTCOME_NO_SLOT, 0, 0));
	SMLM_CHECK_EQ(unit, smlm_engine_peers(h.e, 0)->slots[1].generation, 2);
	SMLM_CHECK(unit, smlm_health_process(h.e, (smlm_app_id_t){ .number = 1 },
	    1, &health) && health.state == SMLM_PROCESS_STOPPED &&
	    health.restarts == 0 && health.class_index == WORKER);
	host_close(&h);
}

/*
 * An app that starts again while a spawn waits for a slot's cleanup: the spawn has
 * begun nothing, and the next processes of the app take the slot as it did.
 */
static void
test_app_restarts_in_wait(smlm_unit_t *unit)
{
	const smlm_app_id_t app = { .number = 1 };
	program_t p = { .code.size = 0 };
	const smlm_peers_t *peers;
	smlm_app_health_t health = { .state = SMLM_APP_RUNNING };
	smlm_result_t r = { .reason = SMLM_RUN_GRANT, .needed = 1 };
	host_t h;

	spawner(&p);
	spawn(&p, TRIPLE(0), WORKER, 1);
	/* One turn is enough for the worker, and too short for its cleanup. */
	smlm_op_yield(&p.code);
	spawn(&p, TRIPLE(1), WORKER, 0);
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 1);
	without_mailbox(&p, SLEEPER_SLOTS);
	sleep_past(&p, 5);
	smlm_op_fault(&p.code, SMLM_ISA_FAULT_BOUNDS);
	p.restarts[p.restart_count++] = (smlm_restart_t){ .class_index = 2,
	    .on_fault = SMLM_IMAGE_FAULT_POLICY_RESTART_APP,
	    .on_exit = SMLM_IMAGE_EXIT_POLICY_STOP, .limit = 1,
	    .window_ms = 1000 };
	host_open(unit, &h, &p, TICK_HZ, 0);
	peers = smlm_engine_peers(h.e, 0);
	/* The started processes come first, so the worker's slot is 2. */
	while (peers->slots[0].taken == 0 && r.reason == SMLM_RUN_GRANT)
		r = smlm_run(h.e, r.needed > 1 ? r.needed : 1, SMLM_NEVER);
	SMLM_CHECK_EQ(unit, peers->slots[0].taken, 3);
	h.clock = 10;
	while (health.state == SMLM_APP_RUNNING && r.reason == SMLM_RUN_GRANT) {
		r = smlm_run(h.e, r.needed > 1 ? r.needed : 1, SMLM_NEVER);
		SMLM_CHECK(unit, smlm_health_app(h.e, app, &health));
	}
	SMLM_CHECK_EQ(unit, health.state, SMLM_APP_RESTARTING);
	SMLM_CHECK(unit, peers->slots[2].cleanup != 0);
	SMLM_CHECK_EQ(unit, peers->slots[2].generation, 1);
	(void)run_through(unit, &h, 10, 0, GRANT);
	SMLM_CHECK(unit, answered(&h, 0, SMLM_ISA_SPAWN_OUTCOME_STARTED, 2, 1));
	SMLM_CHECK(unit, answered(&h, 1, SMLM_ISA_SPAWN_OUTCOME_STARTED, 2, 2));
	SMLM_CHECK_EQ(unit, peers->slots[0].taken, 0);
	SMLM_CHECK_EQ(unit, smlm_spawns_take(&peers->spawns,
	    &peers->spawns.classes[WORKER]), 2);
	host_close(&h);
}

/* A slot whose generations are spent is never taken again. */
static void
test_retired(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	uint32_t spent = 0;
	host_t h;

	spawner(&p);
	for (uint32_t n = 0; n < 3; n++) {
		spawn(&p, TRIPLE(n), WORKER, 1);
		smlm_op_yield(&p.code);
		smlm_op_yield(&p.code);
	}
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 1);
	host_open(unit, &h, &p, TICK_HZ, 0);
	smlm_engine_peers(h.e, 0)->slots[1].generation =
	    SMLM_LAST_GENERATION - 2;
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, answered(&h, 0, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1,
	    SMLM_LAST_GENERATION - 2));
	SMLM_CHECK(unit, answered(&h, 1, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1,
	    SMLM_LAST_GENERATION - 1));
	SMLM_CHECK(unit, answered(&h, 2, SMLM_ISA_SPAWN_OUTCOME_NO_SLOT, 0, 0));
	host_close(&h);
}

/*
 * Two processes that spawn into one class of two slots, for work of many
 * lengths: no slot is taken for both at one time, and no two of their spawns
 * answer one address.
 */
static void
test_two_spawners(smlm_unit_t *unit)
{
	enum { SPAWNS = 6 };
	uint32_t waited = 0;

	for (uint32_t loops = 1; loops < SMLM_ISA_TURN_SIZE; loops += 15) {
		program_t p = { .code.size = 0 };
		const smlm_process_slot_t *s;
		uint32_t next = 1, spent = 0, refused = 0;
		const uint32_t *a, *b;
		smlm_result_t r;
		host_t h;

		spawner(&p);
		p.classes[0].start = p.classes[0].slots = 2;
		for (uint32_t n = 0; n < SPAWNS; n++) {
			spawn(&p, TRIPLE(n), WORKER, loops + n);
			smlm_op_yield(&p.code);
		}
		smlm_op_ret(&p.code, 0, 1);
		worker(&p, 2);
		host_open(unit, &h, &p, TICK_HZ, 0);
		s = smlm_engine_peers(h.e, 0)->slots;
		do {
			r = smlm_run(h.e, next, SMLM_NEVER);
			next = r.needed > 1 ? r.needed : 1;
			spent += r.spent;
			if (s[0].taken != 0 && s[0].taken == s[1].taken)
				smlm_unit_fail(unit, __FILE__, __LINE__,
				    "taken twice");
			waited += s[0].taken != 0 || s[1].taken != 0;
		} while (r.reason == SMLM_RUN_GRANT && spent < 2 * GRANT);
		for (uint32_t i = 0; i < 2 * SPAWNS; i++) {
			a = &frame_of(&h, i / SPAWNS)[TRIPLE(i % SPAWNS)];
			refused += a[0] == SMLM_ISA_SPAWN_OUTCOME_NO_SLOT;
			for (uint32_t j = 0; j < i; j++) {
				b = &frame_of(&h, j / SPAWNS)[TRIPLE(j %
				    SPAWNS)];
				SMLM_CHECK(unit, a[0] !=
				    SMLM_ISA_SPAWN_OUTCOME_STARTED ||
				    memcmp(a, b, 3 * sizeof(a[0])) != 0);
			}
		}
		SMLM_CHECK(unit, refused < 2 * SPAWNS);
		host_close(&h);
	}
	SMLM_CHECK(unit, waited > 0);
}

/*
 * One instruction spawns 2, 1 and 0 into the one slot of a class and waits for
 * its cleanup: the walk of a spawn that waited is over when it is answered, so
 * the last process has 0, for which it lives on.
 */
static void
test_argument_after_wait(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	smlm_label_t loop = smlm_asm_label(&p.code);
	smlm_process_health_t health;
	uint32_t spent = 0;
	host_t h;

	spawner(&p);
	word_in(&p, 20, 3);
	smlm_asm_place(&p.code, loop);
	word_in(&p, TRIPLE(0), WORKER);
	smlm_op_addoi(&p.code, 20, 20, UINT16_MAX);
	smlm_op_mov(&p.code, ARGUMENT, 20);
	smlm_op_spawn(&p.code, TRIPLE(0), ARGUMENT, WORD);
	smlm_op_yield(&p.code);
	smlm_op_jnz(&p.code, 20, loop);
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 1);
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, answered(&h, 0, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1, 2));
	SMLM_CHECK(unit, smlm_health_process(h.e, (smlm_app_id_t){ .number = 1 },
	    1, &health) && health.state != SMLM_PROCESS_STOPPED);
	SMLM_CHECK_EQ(unit, frame_of(&h, 1)[0], 0);
	host_close(&h);
}

/*
 * One instruction spawns with a long argument and then with a short one: each
 * process has its own.
 */
static void
test_long_argument(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(grants); i++) {
		program_t p = { .code.size = 0 };
		smlm_label_t loop = smlm_asm_label(&p.code);
		uint32_t spent = 0;
		host_t h;

		spawner(&p);
		zeros_in(&p, SMLM_EXCHANGE_LIMIT - 8);
		word_in(&p, 20, 2);
		smlm_asm_place(&p.code, loop);
		word_in(&p, 8, WORKER);
		smlm_op_spawn(&p.code, 8, 0, BYTES);
		word_in(&p, 2, 32);
		smlm_op_addoi(&p.code, 20, 20, UINT16_MAX);
		smlm_op_jnz(&p.code, 20, loop);
		smlm_op_ret(&p.code, 0, 1);
		function(&p, 8, WORD, 64);
		spawned(&p, 2, BYTES);
		receive(&p, 4);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_out(unit, &h, 0, grants[i], &spent);
		SMLM_CHECK_EQ(unit, frame_of(&h, 1)[2],
		    (SMLM_EXCHANGE_LIMIT - 8) * 8);
		SMLM_CHECK_EQ(unit, frame_of(&h, 2)[2], 32);
		host_close(&h);
	}
}

/*
 * A process whose heap does not hold its argument faults before its first
 * instruction, and the spawn has answered its address.  The slot is another's
 * afterward.
 */
static void
test_no_room(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	smlm_process_health_t health;
	uint32_t spent = 0;
	host_t h;

	spawner(&p);
	zeros_in(&p, 40);
	word_in(&p, TRIPLE(2), WORKER);
	smlm_op_spawn(&p.code, TRIPLE(2), 0, BYTES);
	smlm_op_yield(&p.code);
	smlm_op_yield(&p.code);
	word_in(&p, TRIPLE(3), WORKER);
	smlm_op_spawn(&p.code, TRIPLE(3), 0, BYTES);
	smlm_op_ret(&p.code, 0, 1);
	function(&p, 8, WORD, 64);
	spawned(&p, 1, BYTES);
	p.classes[WORKER].heap_space_bytes = 16;
	smlm_op_li(&p.code, 7, 1);
	smlm_op_ret(&p.code, 0, 1);
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, answered(&h, 2, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1, 0));
	SMLM_CHECK(unit, answered(&h, 3, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1, 1));
	SMLM_CHECK(unit, faulted(&h, 1, SMLM_ISA_FAULT_HEAP_LIMIT));
	SMLM_CHECK_EQ(unit, frame_of(&h, 1)[7], 0);
	SMLM_CHECK(unit, smlm_health_process(h.e, (smlm_app_id_t){ .number = 1 },
	    1, &health) && health.end == SMLM_END_FAULTED);
	host_close(&h);
}

/*
 * One slot has a process that returns, two that fault and one that returns: its
 * health has the last end and the count of the faults.
 */
static void
test_faults_counted(smlm_unit_t *unit)
{
	static const uint32_t faulting[] = { 0, 1, 1, 0 };
	program_t p = { .code.size = 0 };
	smlm_label_t fault = smlm_asm_label(&p.code);
	smlm_process_health_t health = { .state = 0 };
	uint32_t spent = 0;
	host_t h;

	spawner(&p);
	for (uint32_t n = 0; n < COUNT(faulting); n++) {
		spawn(&p, TRIPLE(n), WORKER, faulting[n]);
		smlm_op_yield(&p.code);
		smlm_op_yield(&p.code);
	}
	smlm_op_ret(&p.code, 0, 1);
	function(&p, 8, WORD, 64);
	spawned(&p, 1, WORD);
	smlm_op_jnz(&p.code, 0, fault);
	smlm_op_ret(&p.code, 0, 1);
	smlm_asm_place(&p.code, fault);
	smlm_op_fault(&p.code, SMLM_ISA_FAULT_BOUNDS);
	host_open(unit, &h, &p, TICK_HZ, 0);
	(void)run_out(unit, &h, 0, GRANT, &spent);
	SMLM_CHECK(unit, answered(&h, 3, SMLM_ISA_SPAWN_OUTCOME_STARTED, 1, 3));
	SMLM_CHECK(unit, smlm_health_process(h.e, (smlm_app_id_t){ .number = 1 },
	    1, &health));
	SMLM_CHECK_EQ(unit, health.end, SMLM_END_RETURNED);
	SMLM_CHECK_EQ(unit, health.faults, 2);
	SMLM_CHECK_EQ(unit, health.restarts, 0);
	SMLM_CHECK(unit, smlm_health_process(h.e, (smlm_app_id_t){ .number = 1 },
	    0, &health));
	SMLM_CHECK_EQ(unit, health.faults, 0);
	host_close(&h);
}

/* A load refuses a class whose entry has fewer slots than its argument. */
static void
test_argument_past_frame(smlm_unit_t *unit)
{
	for (uint32_t slots = 2; slots <= 3; slots++) {
		program_t p = { .code.size = 0 };
		bool loaded = false;
		host_t h;

		spawner(&p);
		smlm_op_ret(&p.code, 0, 1);
		function(&p, slots, WORD, 64);
		spawned(&p, 1, BYTES);
		smlm_op_ret(&p.code, 0, 1);
		host_load(unit, &h, &p, TICK_HZ, 0, &loaded);
		SMLM_CHECK_EQ(unit, loaded, slots == 3);
		host_close(&h);
	}
}

/* A build of 64 bytes, whose root map has the slots of bits. */
static void
collection_point(program_t *p, uint32_t bits)
{
	word_in(p, 4, 64 * 8);
	/* The key of a map: the PC, above the three bits of the window. */
	p->maps[2 * p->map_count] = smlm_asm_next_pc(&p->code) << 3;
	p->maps[2 * p->map_count++ + 1] = bits;
	smlm_op_build(&p->code, 4, 0);
	word_in(p, 7, 64 * 8);
	smlm_op_putz(&p->code, 7);
	smlm_op_seal(&p->code, 4);
}

/*
 * Nothing holds the root maps of an entry to the descriptor of its argument, as
 * nothing holds a map to the words that code computes: the load takes an image in
 * which they disagree, and its processes end by a fault or return.  First the
 * maps call a word a reference that the descriptor calls none, whatever word it
 * is; and then they leave out the one that it calls a reference.
 */
static void
test_maps_against_argument(smlm_unit_t *unit)
{
	static const uint32_t far[] = { 1, 2, 3, 0x7FFFFFFC, 0x80000000,
	    0xFFFFFFFC, UINT32_MAX };
	enum { NEAR = 160, POINTS = 16 };
	uint32_t refused = 0;

	for (uint32_t i = 0; i <= NEAR + COUNT(far); i++) {
		const bool left_out = i == NEAR + COUNT(far);
		program_t p = { .code.size = 0 };
		uint32_t spent = 0;
		host_t h;

		spawner(&p);
		zeros_in(&p, 32);
		word_in(&p, TRIPLE(2), WORKER);
		word_in(&p, ARGUMENT, i < NEAR ? 4 * i : left_out ? 0 :
		    far[i - NEAR]);
		smlm_op_spawn(&p.code, TRIPLE(2), left_out ? 0 : ARGUMENT,
		    left_out ? BYTES : WORD);
		smlm_op_ret(&p.code, 0, 1);
		function(&p, 12, WORD, 64);
		spawned(&p, 1, left_out ? BYTES : WORD);
		for (uint32_t n = 0; n < POINTS; n++)
			collection_point(&p, left_out ? 0 : 1u << 0);
		/* Reached only through a collection: the builds pass the heap. */
		if (left_out)
			smlm_op_ldw(&p.code, 9, 0, 1, 0);
		smlm_op_ret(&p.code, 0, 1);
		host_open(unit, &h, &p, TICK_HZ, 0);
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK(unit, returned(&h, 0) && answered(&h, 2,
		    SMLM_ISA_SPAWN_OUTCOME_STARTED, 1, 0));
		SMLM_CHECK(unit, returned(&h, 1) ||
		    faulted(&h, 1, SMLM_ISA_FAULT_BOUNDS));
		refused += !left_out && !returned(&h, 1);
		host_close(&h);
	}
	/* The collector read the word that the map names. */
	SMLM_CHECK(unit, refused > NEAR / 2);
}

/* The trace of the run below. */
static struct {
	uint8_t	bytes[1 << 16];
	size_t	count;
} trace;

static bool
take(void *ctx SMLM_UNUSED, const void *bytes, size_t count)
{
	if (count > sizeof(trace.bytes) - trace.count)
		return (false);
	memcpy(trace.bytes + trace.count, bytes, count);
	trace.count += count;
	return (true);
}

static uint64_t
required(void *ctx SMLM_UNUSED, const uint8_t *init SMLM_UNUSED)
{
	return (0);
}

/*
 * A trace names the slot of a process that the program began, above the count of
 * those that started, where one has the turn first and where it passes to one, and
 * the reader of traces takes it.
 */
static void
test_trace_names_slots(smlm_unit_t *unit)
{
	static const smlm_trace_limits_t limits = { .bytes = UINT64_MAX,
	    .records = UINT64_MAX, .memory = UINT64_MAX, .fuel = UINT64_MAX,
	    .loads = UINT64_MAX };
	static const smlm_trace_engine_t engine = {
	    .cost_profile = SMLM_IMAGE_COST_PROFILE,
	    .event_bytes = sizeof(smlm_event_t), .required = required };
	const smlm_config_t cfg = { .apps = 1, .normal_bytes = 1 << 17 };
	program_t p = { .code.size = 0 };
	uint32_t dispatched = 0, passed = 0, spent = 0;
	smlm_trace_reader_t reader;
	smlm_trace_record_t rec;
	host_t h;
	const smlm_port_t port = { .ctx = &h, .now = now, .alarm = alarm,
	    .trace = take, .tick_hz = TICK_HZ };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };
	smlm_image_t image;

	spawner(&p);
	spawn(&p, TRIPLE(0), WORKER, 1);
	spawn(&p, TRIPLE(1), WORKER, 1);
	smlm_op_ret(&p.code, 0, 1);
	worker(&p, 2);
	h = (host_t){ .image = smlm_unit_alloc(IMAGE_MAX) };
	image = (smlm_image_t){ .bytes = h.image,
	    .size = image_of(&p, h.image) };
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	arena.base = h.normal = smlm_unit_alloc(arena.bytes);
	trace.count = 0;
	SMLM_CHECK_EQ(unit, smlm_init(&h.e, &arena, 1, &cfg, &port), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_load(h.e, &image, NULL, NULL), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	SMLM_CHECK_EQ(unit, smlm_engine_processes(h.e, 0), 1);
	(void)run_out(unit, &h, 0, GRANT, &spent);

	smlm_trace_reader_init(&reader, SMLM_TRACE_MODE_TRACE, trace.bytes,
	    trace.count, &limits, &engine);
	while (smlm_trace_next(&reader, &rec) == SMLM_TRACE_STATUS_RECORD) {
		if (rec.kind == SMLM_TRACE_KIND_DISPATCH &&
		    smlm_trace_field(&rec, SMLM_TRACE_DISPATCH_OWNER_OFFSET,
		    4) == 0)
			dispatched |= 1u << smlm_trace_field(&rec,
			    SMLM_TRACE_DISPATCH_WORKER_OFFSET, 4);
		else if (rec.kind == SMLM_TRACE_KIND_PASS)
			passed |= 1u << smlm_trace_field(&rec,
			    SMLM_TRACE_PASS_WORKER_OFFSET, 4);
	}
	SMLM_CHECK_EQ(unit, reader.status, SMLM_TRACE_STATUS_COMPLETE);
	SMLM_CHECK_EQ(unit, dispatched | passed, 1u << 0 | 1u << 1 | 1u << 2);
	SMLM_CHECK(unit, passed >> 1 != 0);
	host_close(&h);
}

/* The lowest free slot of a class of any size, through each of its levels. */
static void
test_slots_of_large_classes(smlm_unit_t *unit)
{
	static const uint32_t counts[] = { 1, 32, 33, 1024, 1025, 32768, 65535 };

	for (uint32_t i = 0; i < COUNT(counts); i++) {
		const uint32_t slots = counts[i];
		smlm_spawned_t c = { .first = 7, .slots = slots, .words_at = 1 };
		const smlm_spawns_t spawns = { .classes = &c, .count = 1,
		    .words = smlm_unit_alloc((1 + smlm_spawns_words(slots)) *
		    sizeof(uint32_t)) };

		memset(spawns.words, 0, (1 + smlm_spawns_words(slots)) *
		    sizeof(uint32_t));
		for (uint32_t s = slots; s-- > 0;)
			smlm_spawns_open(&spawns, &c, 7 + s);
		for (uint32_t s = 0; s < slots; s++)
			SMLM_CHECK_EQ(unit, smlm_spawns_take(&spawns, &c), 7 + s);
		SMLM_CHECK_EQ(unit, smlm_spawns_take(&spawns, &c),
		    SMLM_SPAWNS_NO_SLOT);
		smlm_spawns_open(&spawns, &c, 7 + slots - 1);
		smlm_spawns_open(&spawns, &c, 7 + slots / 2);
		SMLM_CHECK_EQ(unit, smlm_spawns_take(&spawns, &c), 7 + slots / 2);
		SMLM_CHECK_EQ(unit, spawns.words[0], 0);
		free(spawns.words);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_spawn),
	SMLM_UNIT_CASE(test_refused),
	SMLM_UNIT_CASE(test_refused_leaves_rings),
	SMLM_UNIT_CASE(test_too_large),
	SMLM_UNIT_CASE(test_lowest_slot),
	SMLM_UNIT_CASE(test_slot_kept),
	SMLM_UNIT_CASE(test_halted),
	SMLM_UNIT_CASE(test_halted_anywhere),
	SMLM_UNIT_CASE(test_app_restarts),
	SMLM_UNIT_CASE(test_app_restarts_in_wait),
	SMLM_UNIT_CASE(test_retired),
	SMLM_UNIT_CASE(test_two_spawners),
	SMLM_UNIT_CASE(test_argument_after_wait),
	SMLM_UNIT_CASE(test_long_argument),
	SMLM_UNIT_CASE(test_no_room),
	SMLM_UNIT_CASE(test_faults_counted),
	SMLM_UNIT_CASE(test_argument_past_frame),
	SMLM_UNIT_CASE(test_maps_against_argument),
	SMLM_UNIT_CASE(test_trace_names_slots),
	SMLM_UNIT_CASE(test_slots_of_large_classes),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
