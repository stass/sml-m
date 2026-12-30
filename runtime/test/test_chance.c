/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What processes draw: the numbers that the specification gives, and engines
 * whose processes draw into their frames, beside others that draw none, a few
 * and many.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "chance.h"
#include "defs.h"
#include "engine.h"
#include "exchange_samples.h"
#include "peers.h"
#include "smlm_chance_vectors.h"
#include "smlm_trace.h"
#include "smlmicro.h"
#include "timed_programs.h"
#include "timers.h"
#include "trace_reader.h"
#include "unit.h"

#ifdef SMLM_TIMERS_COUNTED
smlm_timers_work_t smlm_timers_work;
#endif

#define	COUNT(a)	((uint32_t)(sizeof(a) / sizeof((a)[0])))
#define	DRAWS		4u
#define	APPS		2u
#define	START		0x9E3779B9u

static void
test_vectors(smlm_unit_t *unit)
{
	for (uint32_t i = 0; i < COUNT(smlm_chance_vectors); i++) {
		const smlm_chance_vector_t *v = &smlm_chance_vectors[i];

		SMLM_CHECK_EQ(unit, smlm_chance_draw(v->start, v->app, v->slot,
		    v->generation, v->count), v->number);
	}
}

/* A process that draws DRAWS numbers into its frame's first slots. */
static void
drawer(program_t *p)
{
	without_mailbox(p, DRAWS + 1);
	for (uint32_t i = 0; i < DRAWS; i++)
		smlm_op_chance(&p->code, i);
	smlm_op_ret(&p->code, 0, 1);
}

/* A process that draws count numbers, all into one slot. */
static void
other(program_t *p, uint32_t count)
{
	smlm_label_t more, done;

	without_mailbox(p, 4);
	more = smlm_asm_label(&p->code);
	done = smlm_asm_label(&p->code);
	word_in(p, 0, count);
	word_in(p, 1, 0);
	smlm_op_jeq(&p->code, 0, 1, done);
	smlm_asm_place(&p->code, more);
	smlm_op_chance(&p->code, 2);
	smlm_op_addoi(&p->code, 0, 0, UINT16_MAX);
	smlm_op_jnz(&p->code, 0, more);
	smlm_asm_place(&p->code, done);
	smlm_op_ret(&p->code, 1, 1);
}

/* Whether the process of slot slot of app drew the first DRAWS of its row. */
static bool
drew(const host_t *h, uint32_t start, uint32_t app, uint32_t slot,
    uint32_t generation)
{
	const uint32_t *frame = smlm_engine_peers(h->e, app)->slots[slot].stack;
	bool same = true;

	for (uint32_t i = 0; i < DRAWS; i++)
		same = same && frame[i] ==
		    smlm_chance_draw(start, app, slot, generation, i);
	return (same);
}

static void
open_on(smlm_unit_t *unit, host_t *h, program_t *p, uint32_t apps,
    const smlm_port_t *port)
{
	bool loaded = false;

	hosts_load_on(unit, h, p, apps, port, (smlm_config_t){ .options = 0 },
	    &loaded);
	SMLM_CHECK(unit, loaded);
	SMLM_CHECK_EQ(unit, smlm_start(h->e), SMLM_OK);
}

static void
open_from(smlm_unit_t *unit, host_t *h, program_t *p, uint32_t apps,
    uint32_t start)
{
	open_on(unit, h, p, apps,
	    &(smlm_port_t){ .tick_hz = TICK_HZ, .chance = start });
}

/* An engine draws from the start that its host handed it. */
static void
test_start(smlm_unit_t *unit)
{
	static const uint32_t starts[] = { 0, 1, START, UINT32_MAX };

	for (uint32_t i = 0; i < COUNT(starts); i++) {
		program_t p = { .code.size = 0 };
		uint32_t spent = 0;
		host_t h;

		drawer(&p);
		open_from(unit, &h, &p, 1, starts[i]);
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK(unit, returned(&h, 0) &&
		    drew(&h, starts[i], 0, 0, 0));
		host_close(&h);
	}
}

/*
 * Two apps, each with a process that draws and one beside it that draws none,
 * a few or many, under grants that part their turns otherwise.  What the drawing
 * processes draw is the same beside all of them.
 */
static void
test_apart(smlm_unit_t *unit)
{
	static const uint32_t others[] = { 0, 1, 1000 };
	static const uint32_t grants[] = { GRANT, 16, 23 };

	for (uint32_t i = 0; i < COUNT(others) * COUNT(others) * COUNT(grants);
	    i++) {
		const uint32_t mine = others[i % COUNT(others)];
		const uint32_t theirs =
		    others[i / COUNT(others) % COUNT(others)];
		program_t p[APPS] = { { .code.size = 0 }, { .code.size = 0 } };
		uint32_t spent = 0;
		host_t h;

		other(&p[0], mine);
		drawer(&p[0]);
		drawer(&p[1]);
		other(&p[1], theirs);
		open_from(unit, &h, p, APPS, START);
		(void)run_out(unit, &h, 0,
		    grants[i / COUNT(others) / COUNT(others)], &spent);
		SMLM_CHECK(unit, drew(&h, START, 0, 1, 0));
		SMLM_CHECK(unit, drew(&h, START, 1, 0, 0));
		host_close(&h);
	}
}

/* The next process of a slot draws a row of its own, from its beginning. */
static void
test_next_process(smlm_unit_t *unit)
{
	program_t p = { .code.size = 0 };
	uint32_t spent = 0;
	host_t h;

	drawer(&p);
	open_from(unit, &h, &p, 1, START);
	for (uint32_t generation = 0; generation < 3; generation++) {
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK(unit, returned(&h, 0) &&
		    drew(&h, START, 0, 0, generation));
		smlm_peers_begin(smlm_engine_peers(h.e, 0), 0);
	}
	host_close(&h);
}

/* The init record of a trace, which is the first that its sink takes. */
static uint8_t init_record[SMLM_TRACE_HEADER_SIZE + SMLM_TRACE_INIT_SIZE];

static bool
keep_init(void *ctx SMLM_UNUSED, const void *bytes, size_t count)
{
	if (count == sizeof(init_record))
		memcpy(init_record, bytes, count);
	return (true);
}

/* An engine made as another's trace says draws the same numbers. */
static void
test_replay(smlm_unit_t *unit)
{
	const smlm_port_t recorded = { .trace = keep_init, .tick_hz = TICK_HZ,
	    .chance = START };

	for (uint32_t replayed = 0; replayed < 2; replayed++) {
		smlm_port_t port = recorded;
		program_t p = { .code.size = 0 };
		uint32_t spent = 0, classes;
		smlm_config_t cfg;
		host_t h;

		if (replayed)
			smlm_trace_init_config(
			    init_record + SMLM_TRACE_HEADER_SIZE, &cfg, &port,
			    &classes);
		drawer(&p);
		open_on(unit, &h, &p, 1, &port);
		(void)run_out(unit, &h, 0, GRANT, &spent);
		SMLM_CHECK(unit, returned(&h, 0) && drew(&h, START, 0, 0, 0));
		host_close(&h);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_vectors),
	SMLM_UNIT_CASE(test_start),
	SMLM_UNIT_CASE(test_apart),
	SMLM_UNIT_CASE(test_next_process),
	SMLM_UNIT_CASE(test_replay),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, COUNT(cases), argc, argv));
}
