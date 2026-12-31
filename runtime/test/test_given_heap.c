/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The heap that a load gives each process whose class shares one: the most of
 * the image's range with which the engine holds the whole load.  What is most is
 * found here by asking for the demand of the same program with every heap of the
 * range stated, one after the other, so the cases hold in every build, whatever
 * its blocks take.
 */

#include "defs.h"
#include "process_block.h"
#include "timed_programs.h"

/* The heaps of the range that the cases have, in words. */
#define	LEAST		(SMLM_EXCHANGE_LEAST_HEAP / 4)
#define	SHARE		256u

/* A share for which no block can be laid out. */
#define	HUGE_SHARE	(UINT32_MAX - 3)

/* What a load takes of each memory class, in whole units of an arena. */
typedef struct {
	size_t	fast;
	size_t	normal;		/* with the working memory */
	size_t	kept;		/* without it */
} need_t;

/* The needs of a program at each heap of the range, by its words. */
typedef need_t needs_t[SHARE + 1];

/* A program and its image, which engines borrow. */
typedef struct {
	program_t	 program;
	uint8_t		 bytes[IMAGE_MAX];
	smlm_image_t	 image;
} built_t;

static size_t
round_up(size_t bytes)
{
	return ((bytes + SMLM_ARENA_ALIGN - 1) / SMLM_ARENA_ALIGN *
	    SMLM_ARENA_ALIGN);
}

static void
build(built_t *b, program_t program)
{
	b->program = program;
	b->image.size = image_of(&b->program, b->bytes);
	b->image.bytes = b->bytes;
}

/* p with a shared heap of up to bytes, or with that figure stated. */
static program_t
with_heap(program_t p, uint32_t bytes, bool shares)
{
	for (uint32_t i = 0; i < p.class_count; i++) {
		if (!p.classes[i].shares_heap)
			continue;
		p.classes[i].heap_space_bytes = bytes;
		p.classes[i].shares_heap = shares;
	}
	return (p);
}

/* Fills needs, each of which is at least the one before it. */
static void
measure(smlm_unit_t *unit, program_t p, needs_t needs)
{
	smlm_container_t container;
	smlm_sections_t sections;
	smlm_demand_t demand;
	built_t b;

	for (uint32_t words = 1; words <= SHARE; words++) {
		build(&b, with_heap(p, 4 * words, false));
		SMLM_CHECK_EQ(unit, smlm_container_read(b.image.bytes,
		    b.image.size, &container), SMLM_CONTAINER_ACCEPTED);
		sections = smlm_image_sections(&container);
		SMLM_CHECK_EQ(unit, smlm_load_demand(&sections, &demand),
		    SMLM_OK);
		needs[words] = (need_t){ .fast = round_up(demand.fast),
		    .normal = round_up(demand.normal) + round_up(demand.scratch),
		    .kept = round_up(demand.normal) };
		SMLM_CHECK(unit, words == 1 ||
		    (needs[words].fast >= needs[words - 1].fast &&
		    needs[words].normal >= needs[words - 1].normal));
	}
}

/* The most of the range that fits, in bytes; 0 where the least does not. */
static uint32_t
most(const needs_t needs, size_t fast, size_t normal)
{
	uint32_t words = SHARE;

	while (words >= LEAST && (needs[words].fast > fast ||
	    needs[words].normal > normal))
		words--;
	return (words >= LEAST ? 4 * words : 0);
}

/* An engine for apps apps with fast and normal bytes for their loads. */
static void
engine_open(smlm_unit_t *unit, host_t *h, uint32_t apps, size_t fast,
    size_t normal)
{
	const smlm_port_t port = { .ctx = h, .now = now, .alarm = alarm,
	    .poll = polled, .tick_hz = TICK_HZ };
	const smlm_config_t cfg = { .apps = apps, .fast_bytes = (uint32_t)fast,
	    .normal_bytes = (uint32_t)normal };
	smlm_arena_t arena = { .memory_class = SMLM_MEMORY_NORMAL };

	*h = (host_t){ .clock = 0 };
	SMLM_CHECK_EQ(unit, smlm_size_arenas(&arena, 1, &cfg), SMLM_OK);
	h->normal = smlm_unit_alloc(arena.bytes);
	arena.base = h->normal;
	SMLM_CHECK_EQ(unit, smlm_init(&h->e, &arena, 1, &cfg, &port), SMLM_OK);
}

/* What the engine says that it gave app number, from 1 on; 1 of no app. */
static uint32_t
given(const host_t *h, uint32_t number)
{
	smlm_app_health_t health = { .state = 0 };

	return (smlm_health_app(h->e, (smlm_app_id_t){ .number = number },
	    &health) ? health.given_heap_bytes : 1);
}

/* Loads b, which gets want bytes for a shared heap, or no room for want 0. */
static void
check_load(smlm_unit_t *unit, host_t *h, const built_t *b, uint32_t number,
    uint32_t want)
{
	SMLM_CHECK_EQ(unit, smlm_load(h->e, &b->image, NULL, NULL),
	    want != 0 ? SMLM_OK : SMLM_ERR_MEMORY);
	SMLM_CHECK_EQ(unit, given(h, number), want != 0 ? want : 1);
}

/* Whether both hold an app, and each process slot of a's lies as that of b's. */
static bool
alike(const host_t *a, const host_t *b)
{
	const smlm_peers_t *of_a, *of_b;

	if (smlm_engine_app(a->e, 0) == NULL || smlm_engine_app(b->e, 0) == NULL)
		return (false);
	of_a = smlm_engine_peers(a->e, 0);
	of_b = smlm_engine_peers(b->e, 0);
	if (of_a->slot_count != of_b->slot_count)
		return (false);
	for (uint32_t i = 0; i < of_a->slot_count; i++)
		if ((const uint8_t *)of_a->slots[i].stack - a->normal !=
		    (const uint8_t *)of_b->slots[i].stack - b->normal ||
		    (uint8_t *)of_a->slots[i].objects - a->normal !=
		    (uint8_t *)of_b->slots[i].objects - b->normal)
			return (false);
	return (true);
}

/* A process that waits for a message. */
static void
waiting(program_t *p, bool shares)
{
	function(p, 8, WORD, 64);
	p->classes[p->class_count - 1].shares_heap = shares;
	receive(p, 0);
	smlm_op_ret(&p->code, 0, 1);
}

static program_t
one_process(void)
{
	program_t p = { .code.size = 0 };

	waiting(&p, true);
	return (p);
}

/*
 * A class that states its heap beside two that share: one of two processes, in
 * the memory class memory, and one of a slot to spawn into, in NORMAL.
 */
static program_t
four_slots(uint32_t memory)
{
	program_t p = { .code.size = 0 };

	waiting(&p, false);
	waiting(&p, true);
	p.classes[1].start = p.classes[1].slots = 2;
	p.classes[1].memory = memory;
	waiting(&p, true);
	p.classes[2].start = 0;
	p.classes[2].argument = WORD + 1;
	return (p);
}

/*
 * One load of shared, whose needs these are, into an engine with so much room.
 * It has the most that fits, in the places that the program has that states as
 * much; where that is less than the share the engine refuses the program that
 * states a word more; and a load refused leaves the engine as it was.
 */
static void
check_room(smlm_unit_t *unit, const built_t *shared, const needs_t needs,
    size_t fast, size_t normal)
{
	const uint32_t want = most(needs, fast, normal);
	const smlm_config_t cfg = { .apps = 1, .fast_bytes = (uint32_t)fast,
	    .normal_bytes = (uint32_t)normal };
	host_t h, other;
	smlm_layout_t layout;
	built_t stated;
	uint8_t *tables;

	engine_open(unit, &h, 1, fast, normal);
	SMLM_CHECK(unit, smlm_engine_layout(&cfg, SIZE_MAX, &layout));
	tables = smlm_unit_alloc(layout.tables_end);
	memcpy(tables, h.normal, layout.tables_end);
	check_load(unit, &h, shared, 1, want);
	if (want == 0) {
		SMLM_CHECK(unit, memcmp(tables, h.normal,
		    layout.tables_end) == 0);
	} else {
		engine_open(unit, &other, 1, fast, normal);
		if (want < 4 * SHARE) {
			build(&stated, with_heap(shared->program, want + 4,
			    false));
			SMLM_CHECK_EQ(unit, smlm_load(other.e, &stated.image,
			    NULL, NULL), SMLM_ERR_MEMORY);
		}
		build(&stated, with_heap(shared->program, want, false));
		SMLM_CHECK_EQ(unit, smlm_load(other.e, &stated.image, NULL,
		    NULL), SMLM_OK);
		SMLM_CHECK_EQ(unit, given(&other, 1), 0);
		SMLM_CHECK(unit, alike(&h, &other));
		free(other.normal);
	}
	free(tables);
	free(h.normal);
}

/*
 * Every room from a unit under what the least heap takes to one over what the
 * share does, so the share, the least heap exactly and a unit less of each are
 * among them; and where a class is in FAST, a few rooms of that with each.
 */
static void
test_every_room(smlm_unit_t *unit)
{
	const program_t programs[] = { one_process(),
	    four_slots(SMLM_IMAGE_PROCESS_MEMORY_NORMAL),
	    four_slots(SMLM_IMAGE_PROCESS_MEMORY_FAST) };
	needs_t needs;
	built_t shared;

	for (size_t i = 0; i < sizeof(programs) / sizeof(programs[0]); i++) {
		size_t least, all;

		measure(unit, programs[i], needs);
		build(&shared, with_heap(programs[i], 4 * SHARE, true));
		least = needs[LEAST].normal - SMLM_ARENA_ALIGN;
		all = needs[SHARE].normal + SMLM_ARENA_ALIGN;
		for (size_t room = least; room <= all; room += SMLM_ARENA_ALIGN) {
			check_room(unit, &shared, needs, needs[SHARE].fast, room);
			if (needs[SHARE].fast == 0)
				continue;
			check_room(unit, &shared, needs, needs[LEAST].fast, room);
			check_room(unit, &shared, needs, needs[SHARE / 2].fast,
			    room);
			check_room(unit, &shared, needs,
			    needs[LEAST].fast - SMLM_ARENA_ALIGN, room);
		}
	}
}

/*
 * Where FAST has no share, a program whose classes name both memories gets the
 * heap and the places of the one that names NORMAL alone, in every room.
 */
static void
test_no_fast_share(smlm_unit_t *unit)
{
	const program_t normal = four_slots(SMLM_IMAGE_PROCESS_MEMORY_NORMAL);
	const program_t fast = four_slots(SMLM_IMAGE_PROCESS_MEMORY_FAST);
	built_t in_normal, in_fast;
	needs_t needs;
	host_t a, b;

	measure(unit, normal, needs);
	build(&in_normal, with_heap(normal, 4 * SHARE, true));
	build(&in_fast, with_heap(fast, 4 * SHARE, true));
	for (size_t room = needs[LEAST].normal - SMLM_ARENA_ALIGN;
	    room <= needs[SHARE].normal; room += SMLM_ARENA_ALIGN) {
		const uint32_t want = most(needs, 0, room);

		engine_open(unit, &a, 1, 0, room);
		engine_open(unit, &b, 1, 0, room);
		check_load(unit, &a, &in_normal, 1, want);
		check_load(unit, &b, &in_fast, 1, want);
		SMLM_CHECK(unit, want == 0 || alike(&a, &b));
		free(a.normal);
		free(b.normal);
	}
}

/* A share for which there is no block is searched as any other. */
static void
test_huge_share(smlm_unit_t *unit)
{
	const uint32_t half = SHARE / 2;
	needs_t needs;
	built_t huge;
	host_t h;

	measure(unit, one_process(), needs);
	build(&huge, with_heap(one_process(), HUGE_SHARE, true));
	engine_open(unit, &h, 1, 0, needs[half].normal);
	check_load(unit, &h, &huge, 1, most(needs, 0, needs[half].normal));
	free(h.normal);
	/* Nor is it refused as too large where nothing fits: there is no room. */
	engine_open(unit, &h, 1, 0, needs[LEAST].normal - SMLM_ARENA_ALIGN);
	check_load(unit, &h, &huge, 1, 0);
	free(h.normal);
}

/*
 * The same image gets the same heap in every engine of one configuration, and
 * after a load that was refused for memory or once its blocks were taken; and
 * the app behind it gets the same too.
 */
static void
test_same_after_refusals(smlm_unit_t *unit)
{
	program_t endless = { .code.size = 0 }, large = one_process();
	built_t shared, refused;
	needs_t needs;
	size_t room;
	host_t h;

	measure(unit, one_process(), needs);
	room = needs[SHARE].kept + needs[SHARE / 2].normal;
	/* The code runs off its end, which admission refuses. */
	function(&endless, 8, WORD, 64);
	endless.classes[0].shares_heap = true;
	smlm_op_nop(&endless.code);
	large.classes[0].shares_heap = false;
	large.classes[0].heap_space_bytes = (uint32_t)room;
	build(&shared, with_heap(one_process(), 4 * SHARE, true));
	for (int before = 0; before < 3; before++) {
		engine_open(unit, &h, 2, 0, room);
		if (before == 1) {
			build(&refused, large);
			check_load(unit, &h, &refused, 1, 0);
		} else if (before == 2) {
			build(&refused, with_heap(endless, 4 * SHARE, true));
			SMLM_CHECK_EQ(unit, smlm_load(h.e, &refused.image, NULL,
			    NULL), SMLM_ERR_IMAGE);
		}
		check_load(unit, &h, &shared, 1, 4 * SHARE);
		check_load(unit, &h, &shared, 2,
		    most(needs, 0, room - needs[SHARE].kept));
		free(h.normal);
	}
}

/*
 * Two apps that share, each by a load of its own: the first has its share, and
 * the second the most that the first leaves.
 */
static void
test_order_of_loads(smlm_unit_t *unit)
{
	const program_t programs[] = { one_process(),
	    four_slots(SMLM_IMAGE_PROCESS_MEMORY_NORMAL) };
	needs_t needs[2];
	built_t shared[2];
	size_t room;
	host_t h;

	for (size_t i = 0; i < 2; i++) {
		measure(unit, programs[i], needs[i]);
		build(&shared[i], with_heap(programs[i], 4 * SHARE, true));
	}
	for (size_t first = 0; first < 2; first++) {
		const size_t second = 1 - first;

		room = needs[first][SHARE].kept + needs[second][SHARE / 2].normal;
		engine_open(unit, &h, 2, 0, room);
		check_load(unit, &h, &shared[first], 1, 4 * SHARE);
		check_load(unit, &h, &shared[second], 2, most(needs[second], 0,
		    room - needs[first][SHARE].kept));
		SMLM_CHECK(unit, given(&h, 2) < 4 * SHARE);
		free(h.normal);
	}
}

/* A process that makes a byte string of bytes zeros, and returns. */
static void
filling(program_t *p, uint32_t bytes)
{
	function(p, 8, WORD, 64);
	p->classes[p->class_count - 1].shares_heap = true;
	zeros_in(p, bytes);
	smlm_op_ret(&p->code, 0, 1);
}

/* A process that begins again after each end, whatever the end. */
static program_t
again_and_again(uint32_t bytes)
{
	program_t p = { .code.size = 0 };

	filling(&p, bytes);
	p.restarts[p.restart_count++] = (smlm_restart_t){
	    .on_fault = SMLM_IMAGE_FAULT_POLICY_RESTART,
	    .on_exit = SMLM_IMAGE_EXIT_POLICY_RESTART, .limit = 3,
	    .window_ms = 1000 };
	return (p);
}

/* A process that states its heap and spawns one that shares. */
static program_t
spawns_one(uint32_t bytes)
{
	program_t p = { .code.size = 0 };

	function(&p, 40, WORD, 64);
	p.classes[0].stack_bytes = 160;
	word_in(&p, 0, 1);
	word_in(&p, 31, 0);
	smlm_op_spawn(&p.code, 0, 31, WORD);
	smlm_op_ret(&p.code, 0, 1);
	filling(&p, bytes);
	p.classes[1].start = 0;
	p.classes[1].argument = WORD + 1;
	return (p);
}

/*
 * Runs p with room for normal bytes until nothing is to come: *end is how the
 * last process in slot process ended, and *heap what the load gave.
 */
static void
run_to_end(smlm_unit_t *unit, program_t p, uint32_t process, size_t normal,
    uint32_t *end, uint32_t *heap)
{
	smlm_process_health_t health = { .end = SMLM_END_NONE };
	uint32_t spent = 0;
	uint64_t at = 0;
	built_t b;
	host_t h;

	build(&b, p);
	engine_open(unit, &h, 1, 0, normal);
	SMLM_CHECK_EQ(unit, smlm_load(h.e, &b.image, NULL, NULL), SMLM_OK);
	*heap = given(&h, 1);
	SMLM_CHECK_EQ(unit, smlm_start(h.e), SMLM_OK);
	while (at != SMLM_NEVER)
		at = run_out(unit, &h, at, GRANT, &spent);
	SMLM_CHECK(unit, smlm_health_process(h.e,
	    (smlm_app_id_t){ .number = 1 }, process, &health));
	SMLM_CHECK_EQ(unit, health.restarts, p.restart_count != 0 ? 3 : 0);
	*end = health.end;
	free(h.normal);
}

/*
 * A process that begins again, and one that is spawned, have the heap that the
 * load gave: each makes the longest string for which a stated heap of as many
 * bytes has room, and faults at the next longer one.
 */
static void
test_later_processes(smlm_unit_t *unit)
{
	program_t (*const programs[])(uint32_t) = { again_and_again,
	    spawns_one };
	const uint32_t half = SHARE / 2;
	needs_t needs;

	for (uint32_t i = 0; i < 2; i++) {
		uint32_t bytes = 0, end = SMLM_END_RETURNED, heap = 0, want;
		size_t room;

		measure(unit, programs[i](4), needs);
		room = needs[half].normal;
		want = most(needs, 0, room);
		while (bytes < want && end == SMLM_END_RETURNED) {
			bytes += 4;
			run_to_end(unit, with_heap(programs[i](bytes), want,
			    false), i, room, &end, &heap);
		}
		SMLM_CHECK(unit, bytes > 4 && end == SMLM_END_FAULTED);
		run_to_end(unit, with_heap(programs[i](bytes), 4 * SHARE, true),
		    i, room, &end, &heap);
		SMLM_CHECK_EQ(unit, end, SMLM_END_FAULTED);
		run_to_end(unit, with_heap(programs[i](bytes - 4), 4 * SHARE,
		    true), i, room, &end, &heap);
		SMLM_CHECK_EQ(unit, end, SMLM_END_RETURNED);
		SMLM_CHECK_EQ(unit, heap, want);
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_every_room),
	SMLM_UNIT_CASE(test_no_fast_share),
	SMLM_UNIT_CASE(test_huge_share),
	SMLM_UNIT_CASE(test_same_after_refusals),
	SMLM_UNIT_CASE(test_order_of_loads),
	SMLM_UNIT_CASE(test_later_processes),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
