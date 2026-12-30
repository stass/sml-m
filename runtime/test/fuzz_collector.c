/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the collector; the input format is in fuzz_collector.h.
 * Besides the sanitizers' reports, the target ends its program with a message
 * where one of these promises breaks:
 *
 * - every program that the generator makes well typed is admitted, and none
 *   faults but for want of heap, scratch or stack;
 * - outside a collection, the heap and the scratch hold whole objects up to
 *   their frontiers, each of a size that its shape has, and the start maps mark
 *   exactly their headers; in a well typed program every reference field is
 *   null or names an object of its type;
 * - right after a collection that made its room, every reference field of a
 *   heap object is null or names an object that is not in the scratch;
 * - every collection ends;
 * - the runs in the small heap end alike, at the same place, after the same
 *   fuel and with the same words on the stack, in the heap and in the
 *   scratch: one that stops after each of its first steps, one under the
 *   schedule, and one that runs on, each under a dispatch strategy of its own
 *   and the last two in the memory of a process that was ended before them,
 *   some of them in the middle of a collection;
 * - a well typed program that ends in both ends as it does in a heap so large
 *   that it never collects, with the same scalars and the same objects behind
 *   the slots of its last frame; but for one that ends for want of heap.
 *
 * The seven areas of an object memory lie in one allocation with gaps between
 * them that AddressSanitizer guards, so an access that leaves its area is a
 * report, as one that leaves the block, the stack or a section is.  What the
 * devices lend is an allocation of its own, given back when the scope closes.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "admission.h"
#include "collector_program.h"
#include "fuzz_collector.h"
#include "object.h"
#include "peers.h"
#include "smlmicro.h"
#include "defs.h"
#include "support.h"
#include "units.h"

static smlm_scope_open_t	lend;
static smlm_scope_close_t	take_back;
#define	SAMPLE_SCOPES	{ .open = lend, .close = take_back }
#include "needs_quotas.h"

#ifdef SMLM_SANITIZED
#include <sanitizer/asan_interface.h>
#else
#define	ASAN_POISON_MEMORY_REGION(from, bytes)	((void)(from), (void)(bytes))
#endif

/* The heap in which nothing is ever collected, and what a run may spend. */
#define	LARGE_HEAP	UINT32_C(16384)
#define	LARGE_FUEL	UINT32_C(3000)
#define	SMALL_FUEL	UINT32_C(30000)
/* The steps that a call each is made for, before the quanta grow. */
#define	SINGLE_STEPS	UINT32_C(600)
#define	QUANTUM_MOST	UINT32_C(128)
#define	QUANTUM_LARGE	UINT32_C(8192)
/* The words between two areas, which a sanitizer guards. */
#define	GAP		4
#define	AREAS		7
#define	DEVICES		2
#define	REPAIRS		64

#define	COUNT(array)	(sizeof(array) / sizeof((array)[0]))

/* A device that lends a few bytes of its own. */
typedef struct {
	uint8_t		*bytes;		/* null while it lends none */
	uint32_t	 length;
	uint32_t	 opened;
} driver_t;

/* The memory of a process, and the process that runs in it. */
typedef struct {
	smlm_process_storage_t	 storage;
	smlm_objects_storage_t	 objects_storage;
	smlm_block_layout_t	 layout;
	smlm_objects_t		*objects;
	smlm_process_t		*process;
	uint32_t		*block;
	uint32_t		 block_words;
	uint32_t		*stack;
	uint32_t		 stack_words;
	bool			 always;
	driver_t		 drivers[DEVICES];
	smlm_held_t		 rows[DEVICES];
	smlm_held_t		*held[DEVICES];
	smlm_process_slot_t	 slot;
	smlm_peers_t		 peers;
	const collector_program_t *program;
	const smlm_code_t	*code;
	/* What check_memory() found when it last checked. */
	struct {
		uint32_t	heap;
		uint32_t	scratch;
		uint64_t	collections;
	}			 checked;
} memory_t;

/* How a process ended, if it did, and what it spent. */
typedef struct {
	bool		ended;
	smlm_call_t	call;
	uint32_t	spent;
	uint32_t	pc;
	uint32_t	base;
} end_t;

/* The quanta of the calls of a run. */
typedef enum { EVERY_STEP, SCHEDULED, RUNS_ON } pace_t;

static const smlm_device_t devices[DEVICES] = {
	{ SAMPLE_DEVICE(BUS, "D0", NULL, NULL, NULL, NULL, 1),
	    .places = 1, .unit = 0, .admits = bus_admits },
	{ SAMPLE_DEVICE(BUS, "D1", NULL, NULL, NULL, NULL, 1),
	    .places = 1, .unit = 1, .admits = bus_admits },
};

static uint32_t	lent_count;

/* Ends the program, naming the promise, unless it holds. */
static void
require(bool holds, const char *broken)
{
	if (!holds) {
		fprintf(stderr, "fuzz_collector: a promise broke: %s\n",
		    broken);
		exit(EXIT_FAILURE);
	}
}

/* The same for what the target itself needs. */
static void
need(bool holds, const char *what)
{
	if (!holds) {
		fprintf(stderr, "fuzz_collector: %s\n", what);
		exit(EXIT_FAILURE);
	}
}

static void *
allocate(size_t n)
{
	void *buffer = malloc(n == 0 ? 1 : n);

	need(buffer != NULL, "out of memory");
	return (buffer);
}

/* ----------------------------------------------------------- devices */

static uint64_t
lend(void *state, uint32_t first SMLM_UNUSED, uint32_t second SMLM_UNUSED,
    uint32_t third SMLM_UNUSED, smlm_lent_t *lent)
{
	driver_t *d = state;

	if (d->bytes != NULL)
		return (1);
	d->opened++;
	lent_count++;
	d->length = 1 + d->opened * 5 % 23;
	d->bytes = allocate(d->length);
	for (uint32_t i = 0; i < d->length; i++)
		d->bytes[i] = (uint8_t)(37 * i + d->opened);
	lent->bytes = d->bytes;
	lent->length = d->length;
	return (0);
}

static void
take_back(void *state, uint32_t count SMLM_UNUSED)
{
	driver_t *d = state;

	free(d->bytes);
	d->bytes = NULL;
}

/* ------------------------------------------------------------ memory */

/* The next area, of words words, behind a gap; both begin at a multiple of 8
   bytes, which is what a sanitizer guards exactly. */
static uint32_t
area(uint32_t *end, uint32_t words)
{
	const uint32_t at = *end + GAP;

	*end = at + words + (words & 1);
	return (at);
}

static void
guard(const memory_t *m)
{
	const smlm_block_layout_t *l = &m->layout;
	const struct {
		uint32_t	at, words;
	} areas[AREAS] = {
		{ l->heap_at, l->heap_words + l->heap_shift },
		{ l->scratch_at, l->scratch_words },
		{ l->heap_map_at, smlm_start_map_words(l->heap_words) },
		{ l->scratch_map_at, smlm_start_map_words(l->scratch_words) },
		{ l->mark_at, smlm_start_map_words(l->heap_words) },
		{ l->blocks_at, smlm_start_map_words(l->heap_words) },
		{ l->mark_stack_at, 2 * l->mark_stack_entries },
	};
	uint32_t from = 0;

	for (uint32_t i = 0; i < AREAS; i++) {
		ASAN_POISON_MEMORY_REGION(m->block + from,
		    (areas[i].at - from) * sizeof(uint32_t));
		from = areas[i].at + areas[i].words;
	}
	ASAN_POISON_MEMORY_REGION(m->block + from,
	    (m->block_words - from) * sizeof(uint32_t));
}

/* Lends the memory of a heap, a scratch and a stack; every bit is set. */
static void
lend_memory(memory_t *m, uint32_t heap, uint32_t scratch, uint32_t stack,
    uint32_t entries, bool moves, bool always)
{
	const uint32_t map = smlm_start_map_words(heap);
	uint32_t end = 0;

	m->layout = (smlm_block_layout_t){
		.heap_words = heap,
		.scratch_words = scratch,
		.mark_stack_entries = entries,
		.heap_shift = moves ? SMLM_SHIFT_ROOM(heap) : 0,
	};
	m->layout.heap_at = area(&end, heap + m->layout.heap_shift);
	m->layout.scratch_at = area(&end, scratch);
	m->layout.heap_map_at = area(&end, map);
	m->layout.scratch_map_at = area(&end, smlm_start_map_words(scratch));
	m->layout.mark_at = area(&end, map);
	m->layout.blocks_at = area(&end, map);
	m->layout.mark_stack_at = area(&end, 2 * entries);
	m->block_words = end + GAP;
	m->block = allocate(m->block_words * sizeof(uint32_t));
	memset(m->block, 0xFF, m->block_words * sizeof(uint32_t));
	guard(m);
	m->stack_words = COLLECTOR_FRAME_MOST + stack;
	m->stack = allocate(m->stack_words * sizeof(uint32_t));
	m->always = always;
}

static void
give_back(memory_t *m)
{
	for (uint32_t i = 0; i < DEVICES; i++)
		take_back(&m->drivers[i], 0);
	free(m->stack);
	free(m->block);
}

/* A process of the code at the start of its function 0, over whatever the
   process before it left in the memory. */
static void
start(memory_t *m, const collector_program_t *program, const smlm_code_t *code)
{
	for (uint32_t i = 0; i < DEVICES; i++) {
		take_back(&m->drivers[i], 0);
		m->drivers[i] = (driver_t){ .bytes = NULL };
		m->rows[i] = (smlm_held_t){ .entry = &devices[i],
		    .state = &m->drivers[i], .devices = DEVICES };
		m->held[i] = &m->rows[i];
	}
	m->program = program;
	m->code = code;
	need(smlm_objects_init(&m->objects_storage, m->block, m->block_words,
	    &m->layout, code, &m->objects), "a layout was refused");
	if (m->always)
		smlm_objects_collect_always(m->objects);
	m->slot = (smlm_process_slot_t){ .objects = m->objects,
	    .stack = m->stack, .held = m->held };
	m->peers = (smlm_peers_t){ .slots = &m->slot, .slot_count = 1,
	    .started = 1 };
	need(smlm_process_start(&(smlm_start_t){
		.code = code,
		.objects = m->objects,
		.stack = m->stack,
		.entry = smlm_function_id(FUNCTION_MAIN),
		.stack_words = smlm_words(m->stack_words),
		.scratch_bytes = m->layout.scratch_words * 4,
		.peers = program->lends ? &m->peers : NULL,
	}, &m->storage, &m->process).started, "a start was refused");
	m->slot.process = m->process;
	m->checked.heap = 0;
	m->checked.collections = 0;
}

/* ------------------------------------------------------------- checks */

/* Whether word is null or names an object of the type. */
COLLECTOR_CHECK static bool
of_type(const memory_t *m, uint32_t word, collector_type_t type)
{
	const smlm_access_t any = { .kind = SMLM_ACCESS_COLLECTOR };
	smlm_object_t object;

	if (word == 0)
		return (true);
	if (!smlm_resolve(m->objects, word, &any, &object))
		return (false);
	if (type != TYPE_STRING)
		return (object.shape.raw == SMLM_IMAGE_BUILTIN_SHAPES + type);
	return (object.shape.raw <= SMLM_IMAGE_BUILTIN_SHAPE_LOAN_DESCRIPTOR);
}

/* The type of an object by the shape of its header, TYPE_SCALAR for one whose
   words are numbers. */
COLLECTOR_CHECK static collector_type_t
type_of(uint32_t shape)
{
	return (shape < SMLM_IMAGE_BUILTIN_SHAPES ||
	    shape - SMLM_IMAGE_BUILTIN_SHAPES >= TYPE_SHAPES ? TYPE_SCALAR :
	    (collector_type_t)(shape - SMLM_IMAGE_BUILTIN_SHAPES));
}

/*
 * Whether a payload of size words, the first of them count, is what an object
 * of the shape has.  The records of a scope lie in the scratch alone.
 */
COLLECTOR_CHECK static bool
size_fits(const collector_program_t *p, uint32_t shape, uint32_t size,
    uint32_t count, bool scratch)
{
	const collector_type_t type = type_of(shape);
	uint32_t slots;

	if (shape == SMLM_IMAGE_BUILTIN_SHAPE_BYTE_STRING)
		return (size > 0 && size - 1 == count / 4 + (count % 4 != 0));
	if (shape == SMLM_IMAGE_BUILTIN_SHAPE_BIT_STRING)
		return (size > 0 && size - 1 == count / 32 + (count % 32 != 0));
	if (type == TYPE_SCALAR)
		return (shape < SMLM_IMAGE_BUILTIN_SHAPES && scratch);
	slots = p->slots[collector_stated_by(type)];
	if (!collector_is_array(type))
		return (size == slots);
	if (slots != 0)
		return (size % slots == 0);
	if (type == TYPE_UNITS)
		return (size == 1);
	count *= type == TYPE_HALVES ? 2 : 1;
	return (size > 0 && size - 1 == count / 4 + (count % 4 != 0));
}

/* The objects from block word first to the frontier, and their start map. */
COLLECTOR_CHECK static void
check_space(const memory_t *m, uint32_t first, uint32_t end, uint32_t map_at)
{
	const uint32_t *map = m->block + map_at;
	uint32_t next = first, shape, size;
	collector_type_t type, t;

	for (uint32_t at = first; at < end; at++) {
		require((map[(at - first) / 32] >> (at - first) % 32 & 1) ==
		    (at == next), "the start map differs from the headers");
		if (at != next)
			continue;
		size = smlm_header_size((smlm_header_t){ .raw = m->block[at] });
		require(size < end - at, "an object passes its frontier");
		next = at + 1 + size;
		shape = smlm_header_shape((smlm_header_t){
		    .raw = m->block[at] }).raw;
		require(size_fits(m->program, shape, size,
		    size > 0 ? m->block[at + 1] : 0,
		    first == m->layout.scratch_at),
		    "a header that no creation wrote");
		type = type_of(shape);
		if (m->program->hostile || type == TYPE_SCALAR)
			continue;
		for (uint32_t i = 0; i < size; i++) {
			t = collector_field(type, i);
			require(t == TYPE_SCALAR ||
			    of_type(m, m->block[at + 1 + i], t),
			    "a field names no object of its type");
		}
	}
}

/*
 * The reference fields of the heap's objects, by the bitmaps that the program
 * was admitted with, when a collection has just kept them all.
 */
COLLECTOR_CHECK static void
check_kept(const memory_t *m, uint32_t first, uint32_t end)
{
	const smlm_access_t any = { .kind = SMLM_ACCESS_COLLECTOR };
	collector_type_t type;
	smlm_object_t object;
	uint32_t next, slot, slots, word;
	smlm_header_t header;

	for (uint32_t at = first; at < end; at = next) {
		header = (smlm_header_t){ .raw = m->block[at] };
		next = at + 1 + smlm_header_size(header);
		type = type_of(smlm_header_shape(header).raw);
		if (type == TYPE_SCALAR)
			continue;
		type = collector_stated_by(type);
		slots = m->program->slots[type];
		for (uint32_t i = 0; slots != 0 && at + 1 + i < next; i++) {
			slot = i % slots;
			word = m->block[at + 1 + i];
			if (word == 0 || (smlm_code_shape_bitmap(m->code,
			    smlm_shape_id(SMLM_IMAGE_BUILTIN_SHAPES + type),
			    slot / 32) >> slot % 32 & 1) == 0)
				continue;
			require(smlm_resolve(m->objects, word, &any, &object),
			    "a field that a collection kept names nothing");
			require(object.space != SMLM_SPACE_SCRATCH,
			    "a collection kept a heap object that names the "
			    "scratch");
		}
	}
}

/*
 * Checks both spaces, unless a collection is under way; always, or only where
 * an object came or went since the last time.  stepped says that the last call
 * made one step and did not end the process.
 */
COLLECTOR_CHECK static void
check_memory(memory_t *m, bool always, bool stepped)
{
	const uint32_t heap = smlm_frontier(m->objects, SMLM_SPACE_HEAP);
	const uint32_t scratch = smlm_frontier(m->objects, SMLM_SPACE_SCRATCH);
	const uint64_t count = smlm_objects_collections(m->objects).count;
	const uint32_t first = heap - smlm_heap_used(m->objects);
	bool collected;

	if (smlm_collection_pending(m->objects) || (!always &&
	    m->checked.heap == heap && m->checked.scratch == scratch &&
	    m->checked.collections == count))
		return;
	collected = m->checked.collections != count;
	m->checked.heap = heap;
	m->checked.scratch = scratch;
	m->checked.collections = count;
	check_space(m, first, heap, m->layout.heap_map_at);
	if (stepped && collected)
		check_kept(m, first, heap);
	check_space(m, m->layout.scratch_at, scratch,
	    m->layout.scratch_map_at);
}

/* --------------------------------------------------------------- runs */

/*
 * More fuel than one collection of m takes, whose walks visit every object
 * once more for each at most.
 */
static uint32_t
collection_most(const memory_t *m)
{
	const uint32_t words = 64 + m->layout.heap_words +
	    m->layout.scratch_words + m->stack_words;

	return (words < UINT32_C(8192) ? 16 * words * words : UINT32_MAX / 2);
}

/*
 * The process of m to its end, or until it has spent most, and what the
 * collection under way takes, or has made calls calls.
 */
static end_t
run(memory_t *m, smlm_dispatch_t strategy, pace_t pace,
    const uint8_t schedule[3], uint32_t most, uint32_t calls)
{
	end_t end = { .ended = false };
	smlm_watch_t watch = { .what = "fuzz_collector input",
	    .strategy = strategy };
	smlm_call_work_t work;
	uint32_t needed = 0, quantum;
	uint8_t at;
	bool ended;

	for (watch.call = 0; watch.call < calls && (end.spent < most ||
	    smlm_collection_pending(m->objects)); watch.call++) {
		at = schedule[watch.call % 3];
		quantum = QUANTUM_LARGE;
		watch.stopped = false;
		/* Past the bound, up to the end of this collection alone. */
		if (end.spent >= most ||
		    (pace == EVERY_STEP && watch.call < 2 * SINGLE_STEPS))
			quantum = needed;
		else if (pace == SCHEDULED) {
			quantum = at % (QUANTUM_MOST + 1);
			if (quantum < needed)
				quantum = needed;
			watch.stopped = at > QUANTUM_MOST && needed == 0;
		}
		end.call = smlm_watched_interpret(&watch, m->process,
		    smlm_fuel(quantum), &work, NULL);
		require(end.call.left.raw <= quantum, "a call made fuel");
		end.spent += quantum - end.call.left.raw;
		require(end.spent < most + collection_most(m),
		    "a collection does not end");
		needed = end.call.result == SMLM_ISA_RESULT_OUT_OF_FUEL &&
		    end.call.left.raw == quantum ? end.call.needed.raw : 0;
		ended = smlm_is_end(end.call.result) ||
		    end.call.result == SMLM_ISA_RESULT_WAITING;
		check_memory(m, pace != EVERY_STEP || quantum > QUANTUM_MOST ||
		    watch.call % 64 == 0, pace == EVERY_STEP && !ended &&
		    quantum <= QUANTUM_MOST);
		if (ended) {
			end.ended = true;
			break;
		}
	}
	end.pc = smlm_process_pc(m->process).raw;
	end.base = smlm_process_base(m->process).raw;
	return (end);
}

/* Whether the run ended as only a well typed program does, or did not. */
static bool
ran_well(const end_t *end)
{
	return (!end->ended || end->call.result != SMLM_ISA_RESULT_FAULTED ||
	    end->call.fault == SMLM_ISA_FAULT_HEAP_LIMIT ||
	    end->call.fault == SMLM_ISA_FAULT_REGION_LIMIT ||
	    end->call.fault == SMLM_ISA_FAULT_STACK_LIMIT);
}

static bool
same_end(const end_t *a, const end_t *b)
{
	if (a->call.result != b->call.result || a->pc != b->pc ||
	    a->base != b->base)
		return (false);
	if (a->call.result == SMLM_ISA_RESULT_HALTED)
		return (a->call.value == b->call.value);
	if (a->call.result == SMLM_ISA_RESULT_FAULTED)
		return (a->call.fault == b->call.fault);
	return (a->call.result != SMLM_ISA_RESULT_RETURNED ||
	    a->call.words == b->call.words);
}

/* ---------------------------------------------------------- comparison */

/* Whether both processes, in memories of one layout, hold the same words: on
   the stack and, unless a collection is under way, in the heap and scratch. */
static bool
same_words(const memory_t *a, const memory_t *b)
{
	static const smlm_space_kind_t spaces[] = { SMLM_SPACE_HEAP,
	    SMLM_SPACE_SCRATCH };
	uint32_t end, first;

	if (memcmp(a->stack, b->stack, a->stack_words * sizeof(uint32_t)) != 0)
		return (false);
	if (smlm_collection_pending(a->objects) ||
	    smlm_collection_pending(b->objects))
		return (smlm_collection_pending(a->objects) ==
		    smlm_collection_pending(b->objects));
	for (uint32_t i = 0; i < COUNT(spaces); i++) {
		end = smlm_frontier(a->objects, spaces[i]);
		first = i == 0 ? end - smlm_heap_used(a->objects) :
		    a->layout.scratch_at;
		if (end != smlm_frontier(b->objects, spaces[i]) ||
		    memcmp(a->block + first, b->block + first,
		    (end - first) * sizeof(uint32_t)) != 0)
			return (false);
	}
	return (true);
}

/* The objects of the large heap met so far, each with its twin's word. */
typedef struct {
	const memory_t	*large, *small;
	uint32_t	*twins;		/* by the block word in large */
	uint32_t	*back;		/* by the block word in small */
	uint32_t	*met;
	uint32_t	 count;
} twins_t;

/*
 * Whether the word of the large heap's process stands for what the other's
 * does: null and the image are the same word, and another object of the shape
 * and the size is met, to be compared in its turn, or was with the same twin,
 * which no other object has.
 */
COLLECTOR_CHECK static bool
twin(twins_t *t, uint32_t a, uint32_t b)
{
	const smlm_access_t any = { .kind = SMLM_ACCESS_COLLECTOR };
	smlm_object_t of_a, of_b;

	if (a == 0 || b == 0 || a >> 31 != 0 || b >> 31 != 0)
		return (a == b);
	if (!smlm_resolve(t->large->objects, a, &any, &of_a) ||
	    !smlm_resolve(t->small->objects, b, &any, &of_b) ||
	    of_a.space != of_b.space || of_a.size != of_b.size ||
	    of_a.shape.raw != of_b.shape.raw)
		return (false);
	if (t->twins[of_a.at] == 0) {
		t->twins[of_a.at] = of_b.at;
		if (t->back[of_b.at] == 0)
			t->back[of_b.at] = of_a.at;
		t->met[t->count++] = of_a.at;
	}
	return (t->twins[of_a.at] == of_b.at && t->back[of_b.at] == of_a.at);
}

COLLECTOR_CHECK static bool
same_values(twins_t *t, const end_t *end)
{
	const memory_t *a = t->large, *b = t->small;
	const uint32_t *frame_a = a->stack + end->base;
	const uint32_t *frame_b = b->stack + end->base;
	const collector_program_t *p = a->program;
	uint32_t f = 0, size, at, to;
	collector_type_t type;

	while (f + 1 < p->functions && p->entries[f + 1] <= end->pc)
		f++;
	for (uint32_t slot = 0; slot < COLLECTOR_FRAME; slot++)
		if ((p->scalars[f][slot] && frame_a[slot] != frame_b[slot]) ||
		    (p->references[f][slot] &&
		    !twin(t, frame_a[slot], frame_b[slot])))
			return (false);
	for (uint32_t i = 0; i < t->count; i++) {
		at = t->met[i];
		to = t->twins[at];
		size = smlm_header_size((smlm_header_t){ .raw = a->block[at] });
		type = type_of(smlm_header_shape((smlm_header_t){
		    .raw = a->block[at] }).raw);
		for (uint32_t w = 1; w <= size; w++)
			if (type == TYPE_SCALAR ||
			    collector_field(type, w - 1) == TYPE_SCALAR ?
			    a->block[at + w] != b->block[to + w] :
			    !twin(t, a->block[at + w], b->block[to + w]))
				return (false);
	}
	return (true);
}

static void
compare(const memory_t *large, const memory_t *small, const end_t *end)
{
	twins_t t = { .large = large, .small = small };

	t.twins = calloc(large->block_words, sizeof(*t.twins));
	t.back = calloc(small->block_words, sizeof(*t.back));
	t.met = allocate(large->block_words * sizeof(*t.met));
	need(t.twins != NULL && t.back != NULL, "out of memory");
	require(same_values(&t, end),
	    "the values differ from those of a run that never collects");
	free(t.met);
	free(t.back);
	free(t.twins);
}

/* ---------------------------------------------------------- admission */

/* What admission needs beside the program. */
typedef struct {
	smlm_code_storage_t	 storage;
	uint8_t			 quotas[QUOTAS_WITH_NEEDS];
	const smlm_kind_t	*needs[SAMPLE_KINDS];
	uint32_t		 starts[2];
	uint8_t			*code;
	uint8_t			*scratch;
} admitted_t;

/*
 * Admits the program, whose code is copied into an allocation of its size, or
 * gives NULL.  An instruction that a rule refuses becomes NOPs, a byte each,
 * and the code is tried again.
 */
static const smlm_code_t *
admit(const collector_program_t *p, admitted_t *a)
{
	smlm_sections_t sections;
	smlm_admission_outcome_t outcome;
	smlm_isa_opcode_info_t opcode;
	smlm_isa_trailing_info_t trailing;
	smlm_refusal_t refusal;
	const smlm_code_t *code = NULL;
	size_t bytes;
	uint32_t length, pc;

	static_assert(COUNT(a->starts) * 32 >= COLLECTOR_CONSTANT_WORDS);
	a->code = allocate(p->code_bytes);
	memcpy(a->code, p->code, p->code_bytes);
	sections = (smlm_sections_t){
		.quotas = smlm_least_quotas,
		.quotas_bytes = sizeof(smlm_least_quotas),
		.table = p->table,
		.table_bytes = p->table_bytes,
		.code = a->code,
		.code_bytes = p->code_bytes,
		.shapes = p->shapes,
		.shapes_bytes = sizeof(p->shapes),
		.constants = p->constants,
		.constants_bytes = sizeof(p->constants),
		.root_maps = p->root_maps,
		.root_maps_bytes = p->root_maps_bytes,
		.starts = a->starts,
		.start_words = COUNT(a->starts),
	};
	if (p->lends) {
		sections.quotas = a->quotas;
		sections.quotas_bytes = quotas_with_needs(a->quotas);
		sections.class_count = 1;
		sections.kinds = sample_kinds;
		sections.kind_count = SAMPLE_KINDS;
		sections.needs = a->needs;
		sections.need_room = SAMPLE_KINDS;
	}
	bytes = smlm_admission_scratch_bytes(&sections);
	a->scratch = allocate(bytes);
	for (uint32_t tries = 0; tries < REPAIRS; tries++) {
		outcome = smlm_admit(SMLM_ISA_ROLE_TEST, &sections, a->scratch,
		    bytes, &a->storage, &code, &refusal);
		if (outcome == SMLM_ADMITTED)
			return (code);
		if (!p->hostile || refusal.kind != SMLM_REFUSAL_INSTRUCTION)
			break;
		pc = refusal.instruction.pc.raw;
		if (pc >= p->code_bytes ||
		    !smlm_isa_opcode_lookup(a->code[pc], &opcode) ||
		    !smlm_isa_trailing_lookup(opcode.trailing, &trailing))
			break;
		length = 1u + (opcode.a != SMLM_ISA_OPERAND_NONE) +
		    (opcode.b != SMLM_ISA_OPERAND_NONE) + trailing.bytes;
		for (uint32_t i = 0; i < length && pc + i < p->code_bytes; i++)
			a->code[pc + i] = SMLM_ISA_OPCODE_NOP;
	}
	if (!p->hostile)
		fprintf(stderr, "refused: kind %u, rule %u at PC %u\n",
		    (unsigned)refusal.kind, (unsigned)refusal.instruction.rule,
		    (unsigned)refusal.instruction.pc.raw);
	require(p->hostile, "a well typed program was refused");
	return (NULL);
}

/* ------------------------------------------------------------- target */

static void
run_admitted(const collector_program_t *program, const smlm_code_t *code,
    const uint8_t header[SMLM_FUZZ_COLLECTOR_HEADER],
    smlm_collector_report_t *report)
{
	static const uint8_t entries[] = { 1, 2, 3, 32 };
	static memory_t large, small[2];
	const bool moves = (header[0] & SMLM_FUZZ_MOVES) != 0;
	const bool always = (header[0] & SMLM_FUZZ_WHEN_SHORT) == 0;
	const uint8_t *schedule = header + 4;
	smlm_sched_collector_step_t phase;
	end_t ends[3], reference;

	for (uint32_t i = 0; i < 2; i++) {
		memset(&small[i], 0, sizeof(small[i]));
		lend_memory(&small[i], 16 + header[1] * 2u, header[2],
		    header[3] * 8u, entries[header[0] >> 4 & 3], moves, always);
	}
	start(&small[0], program, code);
	ends[0] = run(&small[0], SMLM_DISPATCH_SWITCH, EVERY_STEP, schedule,
	    SMALL_FUEL, UINT32_MAX);
	report->collections = smlm_objects_collections(small[0].objects).count;
	report->ended = ends[0].ended;
	report->result = ends[0].call.result;
	if (report->result == SMLM_ISA_RESULT_FAULTED)
		report->fault = ends[0].call.fault;

	start(&small[1], program, code);
	(void)run(&small[1], SMLM_DISPATCH_SWITCH, SCHEDULED, schedule,
	    SMALL_FUEL, 1 + header[7]);
	if (smlm_collection_phase(small[1].objects, &phase))
		report->cut[phase] = true;
	for (uint32_t i = 1; i < 3; i++) {
		start(&small[1], program, code);
		ends[i] = run(&small[1], smlm_strategies[i],
		    i == 1 ? SCHEDULED : RUNS_ON, schedule, SMALL_FUEL,
		    UINT32_MAX);
		/* One that ends before the bound is one that they all reach. */
		require(ends[0].ended == ends[i].ended ||
		    (ends[0].ended ? ends[0] : ends[i]).spent >= SMALL_FUEL,
		    "of two runs in heaps of one size one does not end");
		require(!ends[0].ended || !ends[i].ended ||
		    (same_end(&ends[0], &ends[i]) &&
		    ends[0].spent == ends[i].spent &&
		    same_words(&small[0], &small[1])),
		    "two runs in heaps of one size differ");
	}

	for (uint32_t i = 0; i < 3; i++)
		require(program->hostile || ran_well(&ends[i]),
		    "a well typed program faulted");
	if (!program->hostile && ends[0].ended &&
	    !(ends[0].call.result == SMLM_ISA_RESULT_FAULTED &&
	    ends[0].call.fault == SMLM_ISA_FAULT_HEAP_LIMIT)) {
		memset(&large, 0, sizeof(large));
		lend_memory(&large, LARGE_HEAP, header[2], header[3] * 8u, 32,
		    false, false);
		start(&large, program, code);
		reference = run(&large, SMLM_DISPATCH_SWITCH, RUNS_ON, schedule,
		    LARGE_FUEL, UINT32_MAX);
		if (reference.ended &&
		    !(reference.call.result == SMLM_ISA_RESULT_FAULTED &&
		    reference.call.fault == SMLM_ISA_FAULT_HEAP_LIMIT)) {
			require(same_end(&ends[0], &reference),
			    "the end differs from that of a run that never "
			    "collects");
			compare(&large, &small[0], &ends[0]);
			report->compared = true;
		}
		give_back(&large);
	}
	give_back(&small[0]);
	give_back(&small[1]);
}

void
smlm_fuzz_collector(const uint8_t *data, size_t size,
    smlm_collector_report_t *report)
{
	/* Large; the target has no other thread. */
	static collector_program_t program;
	static admitted_t admitted;
	uint8_t header[SMLM_FUZZ_COLLECTOR_HEADER] = { 0 };
	const smlm_code_t *code;
	size_t taken;
	bool hostile;

	memset(report, 0, sizeof(*report));
	lent_count = 0;
	if (size > SMLM_FUZZ_COLLECTOR_MAX_INPUT)
		size = SMLM_FUZZ_COLLECTOR_MAX_INPUT;
	taken = size < sizeof(header) ? size : sizeof(header);
	if (taken > 0)
		memcpy(header, data, taken);
	hostile = (header[0] & SMLM_FUZZ_HOSTILE) != 0;
	collector_program_make(&program, taken > 0 ? data + taken : data,
	    size - taken, hostile, (header[0] & SMLM_FUZZ_LENDS) != 0);
	code = admit(&program, &admitted);
	if (code != NULL) {
		report->admitted = true;
		run_admitted(&program, code, header, report);
		report->lent = lent_count;
	}
	free(admitted.scratch);
	free(admitted.code);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_collector_report_t report;

	smlm_fuzz_collector(data, size, &report);
	return (0);
}
