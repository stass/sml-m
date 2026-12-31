/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Admission of an app's image into an engine:
 * validate, then reserve, then admit, and start nothing.
 *
 * The checks that need no memory come first, as pure decisions over the
 * image: that it lies outside every arena, its container (container.h), and
 * that it holds nothing this build cannot load. What the app needs is then
 * stated whole and reserved through the engine's one funnel
 * (smlm_engine_load), which gives everything back when admission of the code
 * refuses it. Admitted code borrows the image's code section and function
 * table, its shape section, its constant section and its root-map table: a
 * load copies no byte of the image, and keeps in the arenas the admitted
 * code with the start map of its constants and the kinds of its needs, and
 * the app's processes.
 *
 * Each need is bound to a device, by the policy or by the image's request
 * (bound.h).  The policy is judged on its own before the image is read; and once
 * the image's figures stand, each need is decided whole, in their order, before
 * anything is reserved.  A process is then handed the rows of its needs.
 *
 * An image that needs a section past what this build loads (engine.h,
 * smlm_loads_section) is refused as unsupported, never loaded without it.
 * Each process class of the image
 * states its slots and the sizes of a process: the load reserves a block for
 * every slot (process_block.h), object memory included, with the rest, in the
 * memory class the process class names, and starts a process in each slot of
 * the started classes, ready for smlm_start().  How many
 * slots an image has is its own statement, bounded by the engine's shares
 * before the load does work for each.
 *
 * A class that shares a heap states no size of its own: the app's figures bound
 * it, and the load gives each slot of such a class one figure, the greatest
 * between the bounds with which the engine holds the whole load.
 *
 * The slots of the started classes come first, class by class in the order of
 * the table, and those of the spawned ones follow in the same way: the
 * scheduler learns of the first alone, so an empty slot is in none of its
 * searches.
 *
 * A load is the deepest that many a firmware's stack goes, and its three parts,
 * the judgment of the image, admission and the start of the processes, run one
 * after another.  So the first and the last are never inlined: a caller that
 * took one in would keep its frame under admission's.
 */

#include <stdbool.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>

#include "admission.h"
#include "bound.h"
#include "container.h"
#include "defs.h"
#include "devices.h"
#include "engine.h"
#include "image_kinds.h"
#include "interp.h"
#include "peers.h"
#include "process_block.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlmicro.h"
#include "spawns.h"
#include "text_queue.h"

/*
 * What admission reads, and the layout of the app's processes: slots, how many
 * slots its classes have, started, how many of them start, services, how many of
 * its classes have one, timers, how many timer entries its slots have, and
 * started_timers, how many of those the started ones have; heap, the heap of each
 * slot of a class that shares one; end, the bytes of the grant they end at, as
 * reserved; app, the figures that the plan judged; and binding, what binds the needs
 * to devices.
 */
typedef struct load {
	/* The start map and the needs are lent once the blocks are granted. */
	smlm_sections_t		 sections;
	/* The bytes of working memory asked of the engine for admission. */
	size_t			 scratch;
	/*
	 * The bytes of the NORMAL block before the processes' tables: with the
	 * storage of the devices' places, before the text queue, from add_storage()
	 * on.
	 */
	size_t			 tables;
	uint32_t		 slots;
	uint32_t		 started;
	uint32_t		 services;
	uint32_t		 timers;
	uint32_t		 started_timers;
	/* Of the records of the slots whose class restarts. */
	size_t			 restart_bytes;
	/* Of the classes, behind them, 0 where the app spawns none. */
	size_t			 spawned_bytes;
	/* Of the words that say which slots can be taken, behind these. */
	size_t			 open_bytes;
	/* Of the marks behind them, 0 where no class restarts the whole app. */
	size_t			 marks_bytes;
	uint32_t		 tick_hz;
	/* The most registration slots of a process of any class. */
	uint32_t		 registrations;
	uint32_t		 heap;
	/* Whether FAST has a share: without one its classes lie in NORMAL. */
	bool			 has_fast;
	smlm_app_figures_t	 app;
	/*
	 * Where the kinds of the classes' needs lie in the NORMAL block, then the
	 * addresses of their rows (rows_of()) and the storage (storage_at()).
	 */
	size_t			 needs_at;
	smlm_binding_load_t	 binding;
	smlm_app_layout_t	 end;
} load_t;

/*
 * The next slot of a started class, or of a spawned one, in the start of an
 * app's processes, the timer entries of the slots before it, and where the
 * entries of all such slots end.
 */
typedef struct cursor {
	uint32_t	next;
	uint32_t	timers;
	uint32_t	timers_end;
} cursor_t;

/*
 * The next class of a layout: the class, the block of each of its processes,
 * and where those lie in the grant's block of the memory class.
 */
typedef struct placed {
	smlm_class_t		 class;
	smlm_process_block_t	 block;
	smlm_memory_class	 memory;
	smlm_block_run_t	 run;
} placed_t;

static smlm_err	admit_into(void *ctx, const smlm_grant_t *grant,
    smlm_admitted_t *out);
static bool	add_storage(load_t *load);
static bool	place(const load_t *load, uint32_t index,
    smlm_app_layout_t *l, placed_t *out);
static uint32_t	started_slots(const smlm_class_t *c);
static uint32_t	spawned_slots(const smlm_class_t *c);
static size_t	behind_slots(const load_t *load);
static bool	has_service(const smlm_class_t *c);
static bool	next_ask(const load_t *load, uint32_t owner, uint32_t need,
    smlm_need_t *stated, smlm_ask_t *ask);
static bool	find_need(const load_t *load, const smlm_binding_t *binding,
    smlm_ask_t *ask);
static smlm_err	check_bindings(const load_t *load,
    smlm_device_refusal_t *refusal);
static bool	settable(const smlm_kind_t *kind);
static smlm_err	check_settings(const load_t *load,
    smlm_device_refusal_t *refusal);
static smlm_err	bind_need(load_t *load, uint32_t owner, uint32_t need,
    smlm_device_refusal_t *refusal);
static smlm_err	bind_needs(load_t *load, smlm_device_refusal_t *refusal);
static smlm_err	check_units(const load_t *load,
    smlm_device_refusal_t *refusal);
static smlm_held_t *const *hand_devices(const load_t *load,
    const smlm_grant_t *grant, uint32_t first, uint32_t needs,
    smlm_held_t **next, uint32_t process);
static smlm_err	judge_image(const smlm_engine_t *e, const smlm_image_t *image,
    load_t *load, smlm_demand_t *demand, smlm_device_refusal_t *refusal);
static const smlm_kind_t **needs_of(const load_t *load,
    const smlm_grant_t *grant);
static smlm_held_t **rows_of(const load_t *load, const smlm_grant_t *grant);
static size_t	storage_at(const load_t *load);
static smlm_err	plan(load_t *load);
static bool	lay_out(load_t *load, uint32_t heap, smlm_demand_t *demand);
static bool	fits(const smlm_engine_t *e, load_t *load, uint32_t heap,
    smlm_demand_t *demand);
static bool	settle_layout(const smlm_engine_t *e, load_t *load,
    smlm_demand_t *demand);
static bool	sound(const smlm_restart_t *stated);
static bool	restarts_app(const smlm_restart_t *stated);
static bool	restarts(const load_t *load, uint32_t index, uint32_t *next,
    smlm_restart_t *stated);
static size_t	round_up(size_t bytes);
static smlm_err	start_processes(const load_t *load,
    const smlm_grant_t *grant, smlm_admitted_t *out);

/* The funnel's blocks are aligned enough for what admission writes. */
static_assert(alignof(smlm_code_storage_t) <= SMLM_ARENA_ALIGN,
    "the NORMAL block holds the admitted code");

/* bytes rounded up to SMLM_ARENA_ALIGN; bytes is far below SIZE_MAX. */
static size_t
round_up(size_t bytes)
{
	return ((bytes + SMLM_ARENA_ALIGN - 1) & ~(size_t)(SMLM_ARENA_ALIGN - 1));
}

/*
 * The sections this build reads: an image with any other section is not
 * loaded without the part that reads it.  An allow-list, so a kind added
 * to spec/image is refused until a reader takes it.
 */
bool
smlm_loads_section(smlm_image_section_kind_t kind)
{
	return (kind == SMLM_IMAGE_SECTION_KIND_CODE ||
	    kind == SMLM_IMAGE_SECTION_KIND_FUNCTIONS ||
	    kind == SMLM_IMAGE_SECTION_KIND_SHAPES ||
	    kind == SMLM_IMAGE_SECTION_KIND_CONSTANTS ||
	    kind == SMLM_IMAGE_SECTION_KIND_ROOT_MAPS ||
	    kind == SMLM_IMAGE_SECTION_KIND_MESSAGE_SCHEMAS ||
	    kind == SMLM_IMAGE_SECTION_KIND_NEEDS_QUOTAS_AND_PROCESS_CLASSES ||
	    kind == SMLM_IMAGE_SECTION_KIND_DEBUG_METADATA);
}

/* The kinds of the classes' needs, where the plan put them in NORMAL. */
static const smlm_kind_t **
needs_of(const load_t *load, const smlm_grant_t *grant)
{
	return ((void *)((uint8_t *)grant->normal + load->needs_at));
}

/* The addresses of the rows of the classes' needs, behind their kinds. */
static smlm_held_t **
rows_of(const load_t *load, const smlm_grant_t *grant)
{
	return ((void *)(needs_of(load, grant) + smlm_class_needs(&load->app)));
}

/* Where the storage of the devices' places begins in the NORMAL block. */
static size_t
storage_at(const load_t *load)
{
	return (round_up(load->needs_at + smlm_class_needs(&load->app) *
	    (sizeof(smlm_kind_t *) + sizeof(smlm_held_t *))));
}

/* The bytes of the app's text queue: the tables' last, right before its peers. */
static size_t
queue_bytes(const load_t *load)
{
#ifndef SMLM_LOADER_SEED_QUEUE_FOR_ALL
	if (!load->sections.speaks)
		return (0);
#endif
	/* An app without classes has no peers either. */
	return (load->sections.class_count == 0 ? 0 :
	    smlm_text_queue_bytes(load->app.text_ring_bytes));
}

/*
 * Admits the code into the blocks of the grant: the admitted code, the
 * start map of its constants and the kinds of its needs in the NORMAL block,
 * and the instruction-start
 * map in the working memory; then gives the devices' places their storage and
 * starts the app's processes in their blocks.
 */
static smlm_err
admit_into(void *ctx, const smlm_grant_t *grant, smlm_admitted_t *out)
{
	load_t *load = ctx;
	smlm_sections_t *sections = &load->sections;
	smlm_refusal_t refusal;

	/* The start map follows the admitted code in the NORMAL block. */
	sections->starts = (uint32_t *)(void *)((uint8_t *)grant->normal +
	    round_up(sizeof(smlm_code_storage_t)));
	sections->start_words =
	    smlm_admission_start_words(sections->constants_bytes);
	sections->needs = needs_of(load, grant);
	sections->need_room = smlm_class_needs(&load->app);
	switch (smlm_admit(SMLM_ISA_ROLE_APP, sections, grant->scratch,
	    load->scratch, grant->normal, &out->code, &refusal)) {
	case SMLM_ADMITTED:
#ifndef SMLM_LOADER_SEED_LIMIT_CHANGES
		/*
		 * The registration slots are sized by the limit that the load
		 * keeps, and a walk is held to the one that admission read.
		 */
		if (smlm_code_message_limit(out->code) !=
		    load->app.message_limit)
			return (SMLM_ERR_IMAGE);
#endif
		out->held = &load->binding;
		smlm_places_store(&load->binding,
		    (uint8_t *)grant->normal + storage_at(load),
		    (uint8_t *)grant->normal + load->tables -
		    queue_bytes(load));
		return (start_processes(load, grant, out));
	case SMLM_REFUSED:
		return (SMLM_ERR_IMAGE);
	/*
	 * The working memory was sized from the function table, so only a table
	 * that changed since asks for more.
	 */
	case SMLM_SCRATCH_TOO_SMALL:
		return (SMLM_ERR_IMAGE);
	case SMLM_STARTS_TOO_SMALL:
	case SMLM_NEEDS_TOO_SMALL:
		break;
	}
	/*
	 * The start map was sized by the function admission measures it with,
	 * so this is not reached; failing the load is still safe.
	 */
	return (SMLM_ERR_MEMORY);
}

/* The slots of class c a process starts in with the app: all, or none. */
static uint32_t
started_slots(const smlm_class_t *c)
{
	return (c->start != 0 ? c->slots : 0);
}

/* The slots of class c that a program spawns processes into: all, or none. */
static uint32_t
spawned_slots(const smlm_class_t *c)
{
	return (c->start != 0 ? 0 : c->slots);
}

/* The bytes of the records that follow the tables of the slots. */
static size_t
behind_slots(const load_t *load)
{
	return (load->restart_bytes + load->spawned_bytes + load->open_bytes +
	    load->marks_bytes);
}

/* Whether class c is a service: one process, which starts with the app. */
static bool
has_service(const smlm_class_t *c)
{
	return (started_slots(c) == 1);
}

/*
 * Whether the figures of stated are ones that a record is made for: they are
 * judged again, since the bytes that the rules passed may have changed.
 */
static bool
sound(const smlm_restart_t *stated)
{
	return (stated->window_ms != 0 &&
	    stated->limit >= SMLM_IMAGE_LEAST_RESTART_LIMIT &&
	    stated->limit <= SMLM_IMAGE_GREATEST_RESTART_LIMIT);
}

static bool
restarts_app(const smlm_restart_t *stated)
{
	return (stated->on_fault == SMLM_IMAGE_FAULT_POLICY_RESTART_APP);
}

/*
 * Whether class index of the load restarts, by the entry of the table of restarts
 * at *next, which this moves past it: the entries stand in the order of the
 * classes.
 */
static bool
restarts(const load_t *load, uint32_t index, uint32_t *next,
    smlm_restart_t *stated)
{
	if (*next == load->app.restart_count)
		return (false);
	*stated = smlm_restart_at(&load->sections, *next);
	if (stated->class_index != index)
		return (false);
	++*next;
	return (true);
}

/*
 * Lays out the blocks of class index of the load after those l holds, in the
 * memory class it names, or in NORMAL where it names FAST and that has no
 * share.  A class that shares a heap has the one that the load gives.  False
 * when a block, or the layout with them, is too large for any arena, and for a
 * class that shares where none did when that was judged.
 */
static bool
place(const load_t *load, uint32_t index, smlm_app_layout_t *l, placed_t *out)
{
	out->class = smlm_class_at(&load->sections, index);
	if (out->class.shares_heap) {
		if (load->heap == 0)
			return (false);
		out->class.heap_space_bytes = load->heap;
	}
#ifdef SMLM_LOADER_SEED_STATED_HEAP_CHANGED
	/* Seeded fault: a class that states its heap gets the shared one. */
	if (load->heap != 0)
		out->class.heap_space_bytes = load->heap;
#endif
#ifndef SMLM_LOADER_SEED_MEMORY_IGNORED
	out->memory = load->has_fast &&
	    out->class.memory == SMLM_IMAGE_PROCESS_MEMORY_FAST ?
	    SMLM_MEMORY_FAST : SMLM_MEMORY_NORMAL;
#else
	/* Seeded fault: every block is in NORMAL. */
	out->memory = SMLM_MEMORY_NORMAL;
#endif
	if (!smlm_process_block(&out->class, load->app.message_limit,
	    &out->block))
		return (false);
	return (smlm_app_layout_class(l, out->memory, out->block.bytes,
	    out->class.slots, &out->run));
}

/*
 * Starts the processes of the started classes in the blocks lay_out() placed in
 * the grant, and makes those of the spawned classes ready for one to begin in,
 * by the same walk of the class table.  The walk reads each
 * class again, and writes no block that ends past what the load reserved and
 * no slot past those plan() counted, whatever the bytes of the image have
 * become; and it leaves none of those as it was.  What a spawn reads of its
 * class is the copy that is judged here.
 */
[[gnu::noinline]] static smlm_err
start_processes(const load_t *load, const smlm_grant_t *grant,
    smlm_admitted_t *out)
{
	const smlm_sections_t *sections = &load->sections;
	uint8_t *base, *normal = grant->normal;
	uint32_t *services;
	cursor_t started = { .timers_end = load->started_timers }, *at;
	cursor_t spawned = { .next = load->started,
	    .timers = load->started_timers, .timers_end = load->timers };
	uint32_t needs = 0, restart = 0, open = 0, slots;
	size_t restart_bytes = 0;
	smlm_restart_t stated;
	uint8_t *records;
	bool again;
	smlm_held_t *row = load->binding.first;
	smlm_held_t *const *held;
	smlm_process_slot_t *slot;
	smlm_spawned_t *c;
	smlm_peers_t *peers;
	smlm_app_layout_t l;
	placed_t p;

	if (sections->class_count == 0)
		return (SMLM_OK);
	if (!smlm_app_layout(load->tables, load->slots, load->services,
	    load->timers, behind_slots(load), &l))
		return (SMLM_ERR_MEMORY);
	records = normal + l.restarts_at;
	if (load->marks_bytes != 0) {
		out->marks = (void *)(records + behind_slots(load) -
		    load->marks_bytes);
		__builtin_memset(out->marks, 0, load->marks_bytes);
	}
	peers = smlm_app_peers(&l, normal, load->slots);
	peers->started = load->started;
	if (sections->speaks)
		smlm_text_queue_init(peers, load->app.text_ring_bytes);
	/* The grant's blocks are zero, so no slot can be taken yet. */
	if (load->spawned_bytes != 0)
		peers->spawns = (smlm_spawns_t){
			.classes = (void *)(records + load->restart_bytes),
			.words = (void *)(records + load->restart_bytes +
			    load->spawned_bytes),
			.count = sections->class_count,
		};
	if (load->registrations > 0)
		peers->registrations = load->registrations;
	services = (void *)(normal + l.services_at);
	out->given_heap_bytes = load->heap;
	out->peers = peers;
	out->ready = (void *)(normal + l.ready_at);
	out->timers = smlm_due_times(normal + l.timers_at, load->timers);
#ifndef SMLM_LOADER_SEED_EMPTY_READY
	out->count = load->started;
#else
	/* Seeded fault: the scheduler is given the empty slots as well. */
	out->count = load->slots;
#endif
	for (uint32_t i = 0; i < sections->class_count; i++) {
		if (!place(load, i, &l, &p))
			return (SMLM_ERR_IMAGE);
		/*
		 * Seeded faults: without each of these, a class that grew leaves
		 * the grant, one with more slots leaves the slot table, one with
		 * more registration slots leaves the numbers of a word, and one
		 * with more timer entries leaves their table.
		 */
#ifndef SMLM_LOADER_SEED_UNBOUNDED_NORMAL
		if (l.normal > load->end.normal)
			return (SMLM_ERR_IMAGE);
#endif
#ifndef SMLM_LOADER_SEED_UNBOUNDED_FAST
		if (l.fast > load->end.fast)
			return (SMLM_ERR_IMAGE);
#endif
#ifndef SMLM_LOADER_SEED_UNBOUNDED_SLOTS
		if (started_slots(&p.class) > load->started - started.next ||
		    spawned_slots(&p.class) > load->slots - spawned.next)
			return (SMLM_ERR_IMAGE);
#endif
		/*
		 * One word tells the registration slots of the app apart, by
		 * the most of them that a class had when that was judged.
		 */
#ifndef SMLM_LOADER_SEED_UNBOUNDED_REGISTRATIONS
		if (p.class.registrations > load->registrations)
			return (SMLM_ERR_IMAGE);
#endif
		again = restarts(load, i, &restart, &stated);
		slots = p.class.slots;
		if (p.class.start != 0) {
			at = &started;
		} else {
			at = &spawned;
			/* One that gained a restart has no record for it. */
			if (again || p.class.argument == 0)
				return (SMLM_ERR_IMAGE);
		}
#ifndef SMLM_LOADER_SEED_UNBOUNDED_TIMERS
		if ((uint64_t)slots * smlm_class_timers(&p.class, again) >
		    at->timers_end - at->timers)
			return (SMLM_ERR_IMAGE);
#endif
#ifndef SMLM_LOADER_SEED_UNBOUNDED_RESTARTS
		/* Seeded fault: without this, a longer history leaves its table. */
		if (again && (!sound(&stated) ||
		    started_slots(&p.class) * (uint64_t)smlm_restarts_bytes(
		    stated.limit) > load->restart_bytes - restart_bytes))
			return (SMLM_ERR_IMAGE);
#endif
#ifndef SMLM_LOADER_SEED_MARKS_ABSENT
		/* Seeded fault: without this, an app restarts with no marks. */
		if (again && restarts_app(&stated) && load->marks_bytes == 0)
			return (SMLM_ERR_IMAGE);
#endif
		/* A class that gained needs reads no row past those bound. */
		if (p.class.needs > smlm_class_needs(&load->app) - needs)
			return (SMLM_ERR_IMAGE);
#ifndef SMLM_LOADER_SEED_DEVICE_OF_TWO_SLOTS
		/*
		 * Seeded fault: without this, the processes of a class that
		 * gained slots hold one device together.
		 */
		if (p.class.needs != 0 && started_slots(&p.class) != 1)
			return (SMLM_ERR_IMAGE);
#endif
		base = (p.memory == SMLM_MEMORY_FAST ? (uint8_t *)grant->fast :
		    normal) + p.run.at;
		held = NULL;
		if (p.class.needs != 0) {
			held = hand_devices(load, grant, needs, p.class.needs,
			    &row, started.next);
			if (held == NULL)
				return (SMLM_ERR_IMAGE);
			needs += p.class.needs;
		}
		c = NULL;
		if (at == &spawned) {
			if (peers->spawns.count == 0 || smlm_spawns_words(slots) >
			    load->open_bytes / sizeof(uint32_t) - open)
				return (SMLM_ERR_IMAGE);
			c = &peers->spawns.classes[i];
			*c = (smlm_spawned_t){ .first = spawned.next,
			    .slots = slots, .descriptor = p.class.argument - 1,
			    .words_at = open };
			open += smlm_spawns_words(slots);
		}
		for (uint32_t s = 0; s < slots; s++) {
			slot = &peers->slots[at->next];
			slot->held = held;
			/*
			 * Admission judged the class, and this judges the
			 * copy that runs: the mailbox here, the rest in the
			 * start.
			 */
			if (!smlm_mailbox_fits(&p.class, out->code) ||
			    !smlm_process_block_start(&p.block, base, &p.class,
			    out->code, peers,
#ifndef SMLM_LOADER_SEED_ONE_SLOT
			    at->next).started)
#else
			    /* Seeded fault: every process is in the first slot. */
			    0).started)
#endif
				return (SMLM_ERR_IMAGE);
			slot->class_index = i;
			at->timers += smlm_class_timers(&p.class, again);
			slot->timers_end = at->timers;
			if (again) {
				slot->restarts = (void *)(records + restart_bytes);
				smlm_restarts_init(slot->restarts, &stated,
				    load->tick_hz);
				restart_bytes += smlm_restarts_bytes(stated.limit);
			}
			if (c != NULL) {
				/* Empty until a spawn begins a process there. */
				slot->process = NULL;
				slot->starting = 0;
				smlm_spawns_open(&peers->spawns, c, at->next);
			}
			at->next++;
			base += p.run.stride;
		}
		if (!has_service(&p.class))
			continue;
		/* Its one process was the last started. */
		if (peers->service_count == load->services)
			return (SMLM_ERR_IMAGE);
#ifndef SMLM_LOADER_SEED_SERVICE_BY_CLASS
		services[peers->service_count++] = started.next - 1;
#else
		/* Seeded fault: a service is taken for the slot of its class. */
		services[peers->service_count++] = i;
#endif
	}
	smlm_peers_number_registrations(peers);
	return (started.next == load->started && spawned.next == load->slots &&
	    needs == smlm_class_needs(&load->app) &&
	    restart == load->app.restart_count &&
	    peers->service_count == load->services ? SMLM_OK : SMLM_ERR_IMAGE);
}

/*
 * The need of number need, of owner, as the decision on it takes it; false
 * where its kind is known no more, its bytes having changed since the rules
 * passed.  A request that is whole no more is none.
 */
static bool
next_ask(const load_t *load, uint32_t owner, uint32_t need, smlm_need_t *stated,
    smlm_ask_t *ask)
{
	const smlm_sections_t *sections = &load->sections;
	smlm_request_t request;

	*stated = smlm_need_at(sections, &load->app, need);
	*ask = (smlm_ask_t){
		.kind = smlm_kind_identified(sections->kinds,
		    sections->kind_count, stated->kind),
		.field = stated->name,
		.field_bytes = stated->name_bytes,
		.owner = owner,
	};
	if (stated->request != NULL && smlm_request_of(stated, &request)) {
		ask->has_request = true;
		ask->values = request.values;
		ask->value_count = request.value_count;
		ask->name = request.asked;
		ask->name_bytes = request.asked_bytes;
		ask->strings = request.strings;
		ask->strings_bytes = request.strings_bytes;
		ask->end = request.end_policy;
	}
	return (ask->kind != NULL);
}

/* Whether binding is of a need of the image, which *ask then states. */
static bool
find_need(const load_t *load, const smlm_binding_t *binding, smlm_ask_t *ask)
{
	const smlm_sections_t *sections = &load->sections;
	uint32_t end = smlm_class_needs(&load->app), first = 0, needs;
	smlm_need_t stated;

	if (binding->owner == SMLM_OWNER_APP) {
		first = end;
		end = load->app.need_count;
		needs = load->app.setting_count;
	} else if (binding->owner < sections->class_count) {
		for (uint32_t i = 0; i < binding->owner; i++)
			first += smlm_class_at(sections, i).needs;
		needs = smlm_class_at(sections, binding->owner).needs;
	} else {
		return (false);
	}
	for (uint32_t i = 0; i < needs && first + i < end; i++)
		if (next_ask(load, binding->owner, first + i, &stated,
		    ask) && smlm_binding_names(binding, ask))
			return (true);
	return (false);
}

/* Whether each binding of the policy is of one need, and of the need's kind. */
static smlm_err
check_bindings(const load_t *load, smlm_device_refusal_t *refusal)
{
	const smlm_policy_t *policy = load->binding.policy;
	const smlm_board_t *board =
	    smlm_engine_bound(load->binding.engine)->board;
	uint32_t rule = SMLM_RULE_NONE;
	const smlm_binding_t *b;
	smlm_ask_t ask;

	for (uint32_t i = 0; i < policy->binding_count; i++) {
		b = &policy->bindings[i];
		if (!find_need(load, b, &ask))
			rule = SMLM_RULE_BINDING_WITHOUT_NEED;
		for (uint32_t j = 0; j < i && rule == SMLM_RULE_NONE; j++)
			if (smlm_binding_names(&policy->bindings[j], &ask))
				rule = SMLM_RULE_BINDING_WITHOUT_NEED;
		if (rule == SMLM_RULE_NONE &&
		    board->devices[b->device].kind != ask.kind)
			rule = SMLM_RULE_BINDING_OF_ANOTHER_KIND;
		if (rule != SMLM_RULE_NONE) {
			smlm_binding_refused(&load->binding, i, rule, refusal);
			return (SMLM_ERR_CATALOG);
		}
	}
	return (SMLM_OK);
}

/* Whether a need of kind may be a setting. */
static bool
settable(const smlm_kind_t *kind)
{
#ifdef SMLM_LOADER_SEED_ANY_SETTING
	/* Seeded fault: a setting is of any kind. */
	return (kind != NULL);
#else
	return (kind->setting != 0);
#endif
}

/* Whether each setting is of a kind that admits one, whoever binds it. */
static smlm_err
check_settings(const load_t *load, smlm_device_refusal_t *refusal)
{
	const smlm_app_figures_t *app = &load->app;
	smlm_need_t stated;
	smlm_ask_t ask;

	for (uint32_t at = smlm_class_needs(app); at < app->need_count; at++) {
		if (!next_ask(load, SMLM_OWNER_APP, at, &stated, &ask))
			return (SMLM_ERR_IMAGE);
		if (settable(ask.kind))
			continue;
		smlm_need_refused(&ask, at, SMLM_RULE_SETTING_NOT_ADMITTED,
		    refusal);
		refusal->kind = (uint32_t)(ask.kind - load->sections.kinds);
		return (SMLM_ERR_CATALOG);
	}
	return (SMLM_OK);
}

/*
 * Binds the need of number need, of owner.  A setting whose kind was one that
 * admits it and is so no more has changed since it was judged.
 */
static smlm_err
bind_need(load_t *load, uint32_t owner, uint32_t need,
    smlm_device_refusal_t *refusal)
{
	smlm_need_t stated;
	smlm_ask_t ask;

	if (!next_ask(load, owner, need, &stated, &ask))
		return (SMLM_ERR_IMAGE);
#ifndef SMLM_LOADER_SEED_SETTING_TRUSTED
	/* Seeded fault: without this, a setting that changed is of any kind. */
	if (owner == SMLM_OWNER_APP && !settable(ask.kind))
		return (SMLM_ERR_IMAGE);
#endif
	if (smlm_need_binds(&load->binding, &ask, refusal))
		return (SMLM_OK);
	refusal->kind = (uint32_t)(ask.kind - load->sections.kinds);
	return (refusal->rule == SMLM_RULE_ROW_FINDS_NO_ROOM ? SMLM_ERR_MEMORY :
	    SMLM_ERR_CATALOG);
}

/*
 * Binds each need of the image, in their order: no more of them than were
 * judged, whatever the classes count by now, and fewer are found when the
 * processes are handed their devices.  An app of many needs stops at the first
 * that finds no place or whose row finds no room, so this makes at most one pass
 * over the board's table and the record for each place there is, and one more.
 */
static smlm_err
bind_needs(load_t *load, smlm_device_refusal_t *refusal)
{
	const uint32_t settings = smlm_class_needs(&load->app);
	uint32_t at = 0, needs;
	smlm_held_t *before, *row;
	smlm_err err;

	for (uint32_t i = 0; i < load->sections.class_count && at < settings;
	    i++) {
		needs = smlm_class_at(&load->sections, i).needs;
		before = load->binding.last;
		for (uint32_t n = 0; n < needs && at < settings; n++, at++) {
			err = bind_need(load, i, at, refusal);
			if (err != SMLM_OK)
				return (err);
			/* Each row says how many follow it, and the first all. */
			row = before == NULL ? load->binding.first : before->after;
			for (; row != NULL; row = row->after)
				row->devices++;
		}
	}
	if (at != settings)
		return (SMLM_ERR_IMAGE);
	for (; at < load->app.need_count; at++) {
		err = bind_need(load, SMLM_OWNER_APP, at, refusal);
		if (err != SMLM_OK)
			return (err);
	}
	return (SMLM_OK);
}

/* Whether the devices of the load, all bound, fit those of their units. */
static smlm_err
check_units(const load_t *load, smlm_device_refusal_t *refusal)
{
	return (smlm_units_fit(&load->binding, refusal) ? SMLM_OK :
	    SMLM_ERR_CATALOG);
}

/*
 * The rows of a class's needs, of which first lie before it, by their numbers in
 * the table of the grant, where this puts them: those from *next on, which it
 * moves behind them, if they are those of one class of so many needs and of the
 * kinds that admission found; else NULL.  They become those of the app's process
 * slot process.
 */
static smlm_held_t *const *
hand_devices(const load_t *load, const smlm_grant_t *grant, uint32_t first,
    uint32_t needs, smlm_held_t **next, uint32_t process)
{
	const smlm_kind_t *const *kinds = needs_of(load, grant) + first;
	smlm_held_t **held = rows_of(load, grant) + first;
	smlm_held_t *row = *next;

	if (row == NULL || row->devices != needs)
		return (NULL);
	/* Each row says how many follow it, so there are as many. */
	for (uint32_t i = 0; i < needs; i++, row = row->after) {
		if (row->entry->kind != kinds[i])
			return (NULL);
		/* Every need is bound, so no binding is asked for again. */
		row->process = process;
		held[i] = row;
	}
	*next = row;
	return (held);
}

/* Judges the class table and counts what the load takes beside the blocks. */
static smlm_err
plan(load_t *load)
{
	const smlm_sections_t *sections = &load->sections;
	smlm_refusal_t refusal;
	smlm_class_t c;
	uint64_t timers = 0, started_timers = 0, restart_bytes = 0;
	uint64_t open_words = 0;
	bool app_restarts = false;
	uint32_t restart = 0;
	smlm_restart_t stated;
	bool again;

	if (!smlm_quotas_stated(sections, &load->app, &refusal))
		return (SMLM_ERR_IMAGE);
	/*
	 * No size can overflow: the map of a function is at most 2^21 bytes,
	 * and the start map of the constants one bit for each word of a
	 * constant section below 2^31 bytes, and zero for a section too large
	 * to admit.
	 */
	load->needs_at = round_up(round_up(sizeof(smlm_code_storage_t)) +
	    smlm_admission_start_words(sections->constants_bytes) *
	    sizeof(uint32_t));
	/* At most 2^24 needs. */
	load->tables = storage_at(load);
	load->scratch = smlm_admission_scratch_bytes(sections);
	if (sections->class_count == 0)
		return (SMLM_OK);
	load->tables += queue_bytes(load);
	/* Fewer than 2^16 classes of fewer than 2^16 slots: below 2^32. */
	for (uint32_t i = 0; i < sections->class_count; i++) {
		c = smlm_class_at(sections, i);
		load->slots += c.slots;
		load->started += started_slots(&c);
		load->services += has_service(&c);
		again = restarts(load, i, &restart, &stated);
		if (again && !sound(&stated))
			return (SMLM_ERR_IMAGE);
		app_restarts |= again && restarts_app(&stated);
		/* At most 16 restarts of each of fewer than 2^32 slots. */
		if (again)
			restart_bytes += started_slots(&c) *
			    (uint64_t)smlm_restarts_bytes(stated.limit);
		/* Below 2^32 slots of at most 2^16 + 1 entries: below 2^49. */
		timers += (uint64_t)c.slots * smlm_class_timers(&c, again);
		started_timers += (uint64_t)started_slots(&c) *
		    smlm_class_timers(&c, again);
		/* Fewer than 2^12 words for each of fewer than 2^16 classes. */
		if (spawned_slots(&c) != 0)
			open_words += smlm_spawns_words(c.slots);
		if (c.registrations > load->registrations)
			load->registrations = c.registrations;
	}
	/*
	 * Judged with the quotas, on bytes that may have changed since: the
	 * bound is on the figures that the load keeps.
	 */
	if ((uint64_t)load->slots * load->registrations >
	    (uint64_t)UINT32_MAX + 1)
		return (SMLM_ERR_IMAGE);
	if (timers > SMLM_DUE_TIMES_MAX)
		return (SMLM_ERR_MEMORY);
#ifndef SMLM_LOADER_SEED_ANY_SPEAKER
	if (sections->speaks && load->slots > SMLM_TEXT_SPEAKERS_MAX)
		return (SMLM_ERR_MEMORY);
#endif
	load->timers = (uint32_t)timers;
	load->started_timers = (uint32_t)started_timers;
	if (open_words != 0) {
		load->spawned_bytes = sections->class_count *
		    sizeof(smlm_spawned_t);
		load->open_bytes = (size_t)open_words * sizeof(uint32_t);
	}
	if (app_restarts)
		load->marks_bytes = smlm_sched_ready_words(load->slots) *
		    sizeof(uint32_t);
	/* All but those of the restarts are below 2^31 bytes together. */
	if (restart_bytes > SIZE_MAX - load->spawned_bytes - load->open_bytes -
	    load->marks_bytes)
		return (SMLM_ERR_MEMORY);
	load->restart_bytes = (size_t)restart_bytes;
	return (SMLM_OK);
}

/*
 * Adds the storage of the places of the load's devices, all bound, to its tables;
 * false where no arena could hold it.
 */
static bool
add_storage(load_t *load)
{
	size_t places;

	return (smlm_places_size(&load->binding, &places) &&
	    !ckd_add(&load->tables, load->tables, places));
}

/*
 * Lays out the blocks of the planned load with heap as the heap of each slot
 * that shares one, and states in *demand what the whole load then takes.  The
 * caller has set the bytes of the rows there, which stay.  The demand never
 * falls as heap grows.  False when it is too large for any arena.
 */
static bool
lay_out(load_t *load, uint32_t heap, smlm_demand_t *demand)
{
	const uint32_t classes = load->sections.class_count;
	placed_t p;

	load->heap = heap;
	*demand = (smlm_demand_t){
	    .rows = demand->rows,
	    .normal = load->tables, .scratch = load->scratch };
	if (classes == 0)
		return (true);
	if (!smlm_app_layout(load->tables, load->slots, load->services,
	    load->timers, behind_slots(load), &load->end))
		return (false);
	for (uint32_t i = 0; i < classes; i++)
		if (!place(load, i, &load->end, &p))
			return (false);
	demand->normal = load->end.normal;
	demand->fast = load->end.fast;
	return (true);
}

/* Whether e holds the load with heap for each slot that shares one. */
static bool
fits(const smlm_engine_t *e, load_t *load, uint32_t heap,
    smlm_demand_t *demand)
{
#ifndef SMLM_LOADER_SEED_WORKING_MEMORY_LEFT_OUT
	return (lay_out(load, heap, demand) && smlm_engine_holds(e, demand));
#else
	/* Seeded fault: the reservation refuses what this chose. */
	smlm_demand_t kept;

	if (!lay_out(load, heap, demand))
		return (false);
	kept = *demand;
	kept.scratch = 0;
	return (smlm_engine_holds(e, &kept));
#endif
}

/*
 * Lays out the load with the greatest heap of the image's range with which e
 * holds it; false where e does not hold it with the least.  The two figures were
 * judged: whole words, the least at most the share, and both 0 where no class
 * shares.
 */
static bool
settle_layout(const smlm_engine_t *e, load_t *load, smlm_demand_t *demand)
{
#ifndef SMLM_LOADER_SEED_NO_LEAST_HEAP
	uint32_t held = load->app.least_heap_bytes;
#else
	/* Seeded fault: a load gives less than the image can live with. */
	uint32_t held = SMLM_IMAGE_WORD_BYTES;
#endif
	uint32_t refused = load->app.shared_heap_bytes, heap;
#ifndef SMLM_LOADER_SEED_HEAP_WORD_SHORT
	const uint32_t apart = SMLM_IMAGE_WORD_BYTES;
#else
	/* Seeded fault: the search ends a word early. */
	const uint32_t apart = 2 * SMLM_IMAGE_WORD_BYTES;
#endif

#ifdef SMLM_LOADER_SEED_HUGE_SHARE_REFUSED
	/* Seeded fault: a share past the layout's limit is taken for a refusal. */
	if (!lay_out(load, refused, demand))
		return (false);
#endif
	if (fits(e, load, refused, demand))
		return (true);
	if (!fits(e, load, held, demand))
		return (false);
	while (refused - held > apart) {
		heap = held + (refused - held) / (2 * SMLM_IMAGE_WORD_BYTES) *
		    SMLM_IMAGE_WORD_BYTES;
		if (fits(e, load, heap, demand))
			held = heap;
		else
			refused = heap;
	}
	/* The figure tried last may be one that did not fit. */
	return (lay_out(load, held, demand));
}

smlm_err
smlm_load_demand(const smlm_sections_t *sections, smlm_demand_t *out)
{
	load_t load = { .sections = *sections, .has_fast = true };
	smlm_err err = plan(&load);

	out->rows = 0;
	if (err == SMLM_OK && !lay_out(&load, load.app.shared_heap_bytes, out))
		err = SMLM_ERR_MEMORY;
	return (err);
}

/*
 * Plans the load of image, whose policy stands, binds its needs and states in
 * *demand what it takes of e; *refusal is set by a device's rule.
 */
[[gnu::noinline]] static smlm_err
judge_image(const smlm_engine_t *e, const smlm_image_t *image, load_t *load,
    smlm_demand_t *demand, smlm_device_refusal_t *refusal)
{
	smlm_container_t container;
	smlm_image_t bytes;
	smlm_err err;

	if (image == NULL)
		return (SMLM_ERR_IMAGE);
	/* Read once: the host's descriptor is not checked and then reread. */
	bytes = *image;
	if (bytes.bytes == NULL)
		return (SMLM_ERR_IMAGE);
	if (smlm_engine_overlaps(e, bytes.bytes, bytes.size))
		return (SMLM_ERR_ARENA_OVERLAP);
	if (smlm_container_read(bytes.bytes, bytes.size, &container) !=
	    SMLM_CONTAINER_ACCEPTED)
		return (SMLM_ERR_IMAGE);
	for (uint32_t kind = 1; kind <= SMLM_IMAGE_SECTION_KIND_COUNT; kind++)
		if (!smlm_loads_section((smlm_image_section_kind_t)kind) &&
		    smlm_container_section(&container,
		    (smlm_image_section_kind_t)kind).size != 0)
			return (SMLM_ERR_UNSUPPORTED);

	load->sections = smlm_image_sections(&container);
	load->sections.kinds = smlm_engine_kinds(e, &load->sections.kind_count);
	load->has_fast = smlm_engine_has_fast(e);
	load->tick_hz = smlm_engine_tick_hz(e);
	err = plan(load);
	if (err == SMLM_OK)
		err = check_bindings(load, refusal);
	if (err == SMLM_OK)
		err = check_settings(load, refusal);
	if (err == SMLM_OK)
		err = bind_needs(load, refusal);
	if (err == SMLM_OK)
		err = check_units(load, refusal);
	*demand = (smlm_demand_t){ .rows = smlm_rows_bytes(&load->binding) };
#ifndef SMLM_LOADER_SEED_PLACES_LEFT_OUT
	if (err == SMLM_OK &&
	    !(add_storage(load) && settle_layout(e, load, demand))) {
		err = SMLM_ERR_MEMORY;
		/* Storage lies in NORMAL: no device is to blame for FAST. */
		if (smlm_engine_holds(e,
		    &(smlm_demand_t){ .fast = demand->fast }))
			smlm_storage_refused(&load->binding, refusal);
	}
#else
	/* Seeded fault: a heap is chosen as if the devices had no places. */
	if (err == SMLM_OK && !(settle_layout(e, load, demand) &&
	    add_storage(load) && lay_out(load, load->heap, demand)))
		err = SMLM_ERR_MEMORY;
#endif
#ifdef SMLM_LOADER_SEED_SHARE_READ_AGAIN
	/* Seeded fault: the processes are started at the share. */
	load->heap = load->app.shared_heap_bytes;
#endif
	return (err);
}

uint32_t
smlm_image_kinds(const smlm_image_t *image, const smlm_kind_t kinds[],
    uint32_t count)
{
	smlm_container_t container;
	smlm_app_figures_t app;
	smlm_sections_t sections;
	smlm_refusal_t refusal;
	const smlm_kind_t *kind;
	uint32_t named = 0;

	if (image->bytes == NULL ||
	    smlm_container_read(image->bytes, image->size, &container) !=
	    SMLM_CONTAINER_ACCEPTED)
		return (0);
	sections = smlm_image_sections(&container);
	sections.kinds = kinds;
	sections.kind_count = count;
	if (!smlm_quotas_stated(&sections, &app, &refusal))
		return (0);
	for (uint32_t i = 0; i < app.need_count; i++) {
#ifdef SMLM_LOADER_SEED_FIRST_KIND_ALONE
		/* Seeded fault: the needs behind the first are not read. */
		if (i > 0)
			break;
#endif
		kind = smlm_kind_identified(kinds, count,
		    smlm_need_at(&sections, &app, i).kind);
		/* The table has them all: a need of no known kind is refused above. */
		if (kind != NULL)
			named |= 1u << (kind - kinds);
	}
	return (named);
}

smlm_err
smlm_load(smlm_engine_t *e, const smlm_image_t *image,
    const smlm_policy_t *policy, smlm_app_id_t *out)
{
	static const smlm_policy_t nothing = { .binding_count = 0 };
	smlm_device_refusal_t refusal = { .rule = SMLM_RULE_NONE };
	load_t load = { .binding = { .engine = e,
	    .policy = policy != NULL ? policy : &nothing } };
	smlm_demand_t demand;
	smlm_err err;

	err = smlm_engine_takes_app(e);
	if (err == SMLM_OK && !smlm_policy_stands(&load.binding, &refusal))
		err = SMLM_ERR_CATALOG;
	if (err == SMLM_OK)
		err = judge_image(e, image, &load, &demand, &refusal);
	if (err == SMLM_OK)
		err = smlm_engine_load(e, &demand, admit_into, &load);
	if (err != SMLM_OK) {
		/* What an earlier need left of a decision that passed is none. */
		if (refusal.rule == SMLM_RULE_NONE)
			refusal = (smlm_device_refusal_t){
			    .rule = SMLM_RULE_NONE };
		smlm_engine_refused(e, &refusal);
	} else if (out != NULL) {
		*out = (smlm_app_id_t){ .number = smlm_engine_apps(e) };
	}
	return (err);
}
