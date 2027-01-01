/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The engine core: the checks of smlm_init() on what the host passes, the
 * placement of the engine in its arenas, the funnel through which a load
 * reserves, smlm_start(), and smlm_run(), which drives the scheduler
 * (scheduler.h) over the started processes.
 *
 * Everything the host passes is checked before anything is written: each check
 * is a pure function of the arguments that returns its refusal, and
 * smlm_init() writes the engine only once all have passed, from copies of the
 * host's structures that it checked.  Sizes are computed with checked
 * arithmetic against the largest size of the target, so nothing wraps on a
 * 32-bit target either.
 *
 * A run is the scheduler's loop (smlm_sched_run) with the engine as its
 * environment: the observation reads the port's clock and maps it to the
 * period, the poll reads the stop flag and the run's other reasons to return,
 * and the worker call is the interpreter on the slot's process, lent the one
 * reader of the stop flag for the polls inside the call, whose answer is
 * checked against the scheduler's contract before the scheduler sees it.  The
 * decisions are the scheduler's; this file applies them and is the edge where
 * the clock, the alarm and the stop flag are read and written.
 *
 * An app's processes are its process slots (process_block.h), which its load
 * filled and which the scheduler's rotation of the app numbers alike.  The
 * engine enters a process by calling the interpreter on it, and what the call
 * leaves of it, a stop or a turn's end in the middle of an instruction
 * included, stays in its own block until it is entered again.
 *
 * This build is a stopgap behind the scheduler's and the engine's interfaces:
 * an app has weight 1 and no cap, since this build reads no app policy from an
 * image; and of the service sources, one for each queue and then those of
 * timers (timers.h) and of the signals of devices (watches.h), only
 * the last two ever have work.  Each queue has its ring (ring.h), into which
 * smlm_post_isr() posts and whose published records every observation admits,
 * in queue order; nothing in this build takes them, so a ring takes
 * queue_records posts and then counts losses.
 *
 * The engine writes the replay trace, if anybody reads it, through its one
 * writer (trace_writer.h) to the port's sink: each host call it records (init,
 * start, run, stop_app) with its result, each intake of a run as it is read
 * (the observation's clock reading, the period it enters, what each queue
 * admits with the records' bytes, a poll that finds the stop flag), and each
 * decision the scheduler reports (scheduler.h).  The writer only takes values:
 * nothing the engine decides reads it back, so a sink that refuses or is
 * absent changes no decision.  Before each load of the stop flag the engine
 * hands the port's poll() what the run has spent, so a port can request the
 * stop a trace recorded there.  None of a load's records is written: no loader
 * makes them.
 */

#include <stdatomic.h>
#include <stdckdint.h>
#include <stdint.h>

#include "defs.h"
#include "bound.h"
#include "devices.h"
#include "engine.h"
#include "interp.h"
#include "period.h"
#include "scheduler.h"
#include "smlmicro.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlm_sched.h"
#include "stop_poll.h"
#include "timers.h"
#include "watches.h"
#include "trace_writer.h"

/* The memory classes, which index the engine's spaces less 1. */
#define CLASSES		3

/* The sources that are no queue's: that of timers and that of signals. */
#define ENGINE_SOURCES	2u

/* What a source needs at most for its next tranche. */
#define DEAREST_TRANCHE							\
	(SMLM_SCHED_TIMER_TRANCHE > SMLM_SCHED_WATCH_TRANCHE ?		\
	    SMLM_SCHED_TIMER_TRANCHE : SMLM_SCHED_WATCH_TRANCHE)

/* The bounds of a port's tick rate. */
#define TICK_HZ_MIN	1000u
#define TICK_HZ_MAX	1000000000u

#define OPTIONS		SMLM_OPTION_SINGLE_STEP

/* A turn's base quantum; a test build may set a shorter one. */
#ifndef SMLM_ENGINE_TURN
#define SMLM_ENGINE_TURN	SMLM_ISA_TURN_SIZE
#endif

/* The price of a unit of a cleanup; that test build may set the one it models. */
#ifndef SMLM_ENGINE_CLEANUP_STEP
#define SMLM_ENGINE_CLEANUP_STEP	SMLM_SCHED_CLEANUP_STEP
#endif

typedef struct smlm_app_slot smlm_app_slot_t;
typedef struct smlm_space smlm_space_t;

/*
 * An app slot.  A zeroed slot holds no app; smlm_engine_load() fills one, and
 * smlm_start() activates it with the rest.  The scheduler's books of the app
 * are in the engine's books table at the same index, and their rotation counts
 * the app's process slots.  served is the account of the ordinary service work
 * done for it and mandatory that of the mandatory work, in fuel, saturating.
 * Of an app that has halted visited is the count of its process slots that the
 * halt has visited, all of them where nothing had started, and empty that of
 * those with nothing left to clean up.  restarting says that it is to start
 * again, which the fault of the process in slot asker asked for, once that
 * slot's wait after the last cleanup is over: until then each slot that is
 * empty has its next process prepared and is marked in marks, words of the
 * scheduler's (smlm_sched_wake_marked) that an app has where a class restarts
 * it.  lost says that a slot of the app is retired, so that it cannot start
 * again.  escalated says that it halted for good because a process or the app
 * could not be started again.  given_heap_bytes is what its load gave each slot
 * of a class that shares a heap.
 */
struct smlm_app_slot {
	const smlm_code_t	*code;
	smlm_peers_t		*peers;
	uint64_t		 served;
	uint64_t		 mandatory;
	uint32_t		*marks;
	uint32_t		 visited;
	uint32_t		 empty;
	uint32_t		 asker;
	uint32_t		 given_heap_bytes;
	bool			 restarting;
	bool			 lost;
	bool			 escalated;
};

/* One arena as the engine takes from it: bytes [0, used) are taken. */
struct smlm_space {
	uint8_t		*base;
	size_t		 bytes;
	size_t		 used;
};

/*
 * What a poll reaches: the stop flag, the port, and what the run has spent in
 * the calls that have returned and in the turns that ended in this one.  The
 * interpreter is lent this and not the engine, so a poll inside a call cannot
 * read the process, whose saved PC and frame base are those of the call's start
 * until the call returns.
 */
typedef struct {
	/* Nonzero: return to the host.  Set from any context. */
	_Atomic uint32_t	 stop_flag;
	uint32_t		 spent;		/* at most the run's grant */
	const smlm_port_t	*port;
} poll_point_t;

/*
 * The mandatory queue's work: the halts under way, of which halting is the
 * first app, or the count of the app slots without one; and, behind them, the
 * resets that ended processes owe, one for each device.  The processes stand in
 * the order of their ends: first is the first row of the one at the front, or
 * NULL, next that of its devices whose reset is next, and last the first row of
 * the one at the back.
 * No other unit runs while any of this is left, so no process is in the queue
 * twice: the next one in its slot begins after its resets.
 */
typedef struct {
	uint32_t	 halting;
	smlm_held_t	*first;
	smlm_held_t	*next;
	smlm_held_t	*last;
} mandatory_t;

/*
 * An engine.  It sits at the base of its NORMAL arena, and all its state
 * is here or in its arenas.
 */
struct smlm_engine {
	smlm_config_t		 config;
	smlm_port_t		 port;
	/* The arenas by class less 1; one the host did not pass is empty. */
	smlm_space_t		 arenas[CLASSES];
	/*
	 * What each class, by class less 1, has left of its share of the
	 * configuration, exactly as configured: the padding that rounds an
	 * arena up is not room.  smlm_init() checked that each arena holds
	 * the shares of the classes it holds rounded up, and a load takes no
	 * more than these, so no space's used passes its bytes.
	 */
	size_t			 room[CLASSES];
	/* Lent of NORMAL to the load that is being decided, behind used. */
	size_t			 lent;
	smlm_app_slot_t		*apps;
	/* The rings of the config.queues queues, ring_bytes apart. */
	uint8_t			*rings;
	size_t			 ring_bytes;
	/* The scheduler over the apps, whose books are a table in NORMAL. */
	smlm_sched_t		 sched;
	/*
	 * A source for each queue, never ready, and then those of timers and of
	 * the devices' signals.
	 */
	smlm_sched_service_t	 service;
	/* The due times that the source of timers serves. */
	smlm_timers_t		 timers;
	/* The devices that the loaded apps hold, and who is told of them. */
	smlm_bound_t		 bound;
	smlm_watches_t		 watches;
	/* The periods that ended with service work that their cap left over. */
	uint32_t		 overruns;
	/* Of the last load that was refused, for smlm_health(). */
	smlm_device_refusal_t	 refusal;
	/* What is still to do, kept across returns. */
	mandatory_t		 mandatory;
	/* The largest clock reading so far, at most SMLM_CLOCK_END. */
	uint64_t		 clock;
	/* The period of the configuration's that clock lies in. */
	smlm_period_t		 period;
	/* smlm_start() has activated the apps; no load follows. */
	bool			 started;
	poll_point_t		 poll_point;
	/* The fuel spent since smlm_init(), saturating: a trace's fuel count. */
	uint64_t		 fuel;
	/* The replay trace, to the port's sink; with none it writes nothing. */
	smlm_trace_writer_t	 trace;
};

static_assert(alignof(smlm_engine_t) <= SMLM_ARENA_ALIGN,
    "the engine sits at an arena's base");
static_assert(alignof(smlm_app_slot_t) <= SMLM_ARENA_ALIGN,
    "the app table follows the engine at an aligned offset");
static_assert(alignof(smlm_sched_app_t) <= SMLM_ARENA_ALIGN,
    "the books follow the app table at an aligned offset");
static_assert(SMLM_DUE_NEVER == SMLM_NEVER,
    "without a due time there is no wake time");
static_assert(SMLM_SHARED_WORDS_NEVER_WAIT,
    "an interrupt handler stores the stop flag: lock-free, or the port's "
    "access functions");

/* An address range [start, end) of the host's. */
typedef struct {
	uintptr_t	start;
	uintptr_t	end;
} range_t;

static bool		 grow(uint64_t *acc, uint64_t bytes, uint64_t limit);
static smlm_err		 check_config(const smlm_config_t *cfg,
    smlm_layout_t *layout);
static smlm_err		 check_port(const smlm_port_t *port);
static smlm_err		 classify(const smlm_arena_t arenas[], size_t count,
    const smlm_config_t *cfg, const smlm_arena_t *by_class[CLASSES]);
static smlm_err		 check_align(const smlm_arena_t *by_class[CLASSES]);
static smlm_err		 check_overlap(const smlm_arena_t *by_class[CLASSES],
    const smlm_arena_t arenas[], size_t count, const smlm_config_t *cfg,
    const smlm_port_t *port, const void *ctx, smlm_engine_t **out);
static smlm_err		 check_tables_apart(
    const smlm_arena_t *by_class[CLASSES], const smlm_config_t *cfg);
static smlm_err		 check_size(const smlm_arena_t *by_class[CLASSES],
    const smlm_layout_t *layout);
static size_t		 arena_need(const smlm_arena_t *by_class[CLASSES],
    const smlm_layout_t *layout, smlm_memory_class cls);
static bool		 shares_byte(range_t a, range_t b);
static range_t		 object_range(const void *object, size_t bytes);
static void		 init_sched(smlm_engine_t *e, smlm_sched_app_t *books,
    uint32_t *sources);
static uint32_t		 arena_classes(const smlm_arena_t *by_class[CLASSES]);
static void		 write_result(smlm_engine_t *e, smlm_err code);
static void		 admit(smlm_engine_t *e, uint32_t queue);
static void		 count_overrun(smlm_engine_t *e);
static uint32_t		 watch_source(const smlm_engine_t *e);
static bool		 halt_under_way(const smlm_engine_t *e, uint32_t app);
static void		 start_again(smlm_engine_t *e, uint32_t app);
static smlm_end_kind_t	 kind_of(smlm_isa_result_t result);

/*
 * Adds bytes, rounded up to SMLM_ARENA_ALIGN, to *acc; false, leaving *acc
 * alone, when the sum passes limit.
 */
static bool
grow(uint64_t *acc, uint64_t bytes, uint64_t limit)
{
	uint64_t rounded, sum;

	if (ckd_add(&rounded, bytes, (uint64_t)SMLM_ARENA_ALIGN - 1))
		return (false);
	rounded &= ~((uint64_t)SMLM_ARENA_ALIGN - 1);
	if (ckd_add(&sum, *acc, rounded) || sum > limit)
		return (false);
	*acc = sum;
	return (true);
}

bool
smlm_engine_layout(const smlm_config_t *cfg, size_t limit, smlm_layout_t *out)
{
	uint64_t apps_at, books, books_at, dma, fast, normal, normal_and_fast;
	uint64_t firsts, firsts_at, ring_bytes, rings, rings_at;
	uint64_t sources_at;
	uint64_t table, tables_end, timers, timers_at;
	uint32_t sources;

	apps_at = 0;
	fast = 0;
	dma = 0;
	if (!grow(&apps_at, sizeof(smlm_engine_t), limit))
		return (false);
	if (ckd_mul(&table, (uint64_t)cfg->apps, sizeof(smlm_app_slot_t)))
		return (false);
	tables_end = apps_at;
	if (!grow(&tables_end, table, limit))
		return (false);
#ifdef SMLM_ENGINE_SEED_ROOM_OF_TABLE
	/* Seeded fault: the tables have a row for each entry of the board's. */
	if (cfg->board != NULL && !grow(&tables_end,
	    (uint64_t)cfg->board->device_count * sizeof(smlm_held_t), limit))
		return (false);
#endif
	if (ckd_mul(&books, (uint64_t)cfg->apps, sizeof(smlm_sched_app_t)))
		return (false);
	books_at = tables_end;
	if (!grow(&tables_end, books, limit))
		return (false);
	if (ckd_add(&sources, cfg->queues, ENGINE_SOURCES))
		return (false);
	sources_at = tables_end;
	if (!grow(&tables_end, (uint64_t)smlm_sched_ready_words(sources) *
	    sizeof(uint32_t), limit))
		return (false);
	if (ckd_mul(&timers, (uint64_t)cfg->apps, sizeof(smlm_due_times_t)) ||
	    ckd_mul(&firsts, (uint64_t)cfg->apps, SMLM_DUE_TIME_BYTES) ||
	    cfg->apps > SMLM_DUE_TIMES_MAX)
		return (false);
	timers_at = tables_end;
	if (!grow(&tables_end, timers, limit))
		return (false);
	firsts_at = tables_end;
	if (!grow(&tables_end, firsts, limit))
		return (false);
	ring_bytes = 0;
	if (cfg->queues != 0)
		ring_bytes = smlm_ring_bytes(cfg->queue_records);
	if (ckd_mul(&rings, (uint64_t)cfg->queues, ring_bytes))
		return (false);
	rings_at = tables_end;
	if (!grow(&tables_end, rings, limit))
		return (false);
	normal = tables_end;
	if (!grow(&normal, cfg->normal_bytes, limit) ||
	    !grow(&fast, cfg->fast_bytes, limit) ||
	    !grow(&dma, cfg->dma_bytes, limit))
		return (false);
	normal_and_fast = normal;
	if (!grow(&normal_and_fast, fast, limit))
		return (false);
	*out = (smlm_layout_t){
		.apps_at = (size_t)apps_at,
		.books_at = (size_t)books_at,
		.sources_at = (size_t)sources_at,
		.timers_at = (size_t)timers_at,
		.firsts_at = (size_t)firsts_at,
		.rings_at = (size_t)rings_at,
		.ring_bytes = (size_t)ring_bytes,
		.tables_end = (size_t)tables_end,
		.fast = (size_t)fast,
		.normal = (size_t)normal,
		.normal_and_fast = (size_t)normal_and_fast,
		.dma = (size_t)dma,
	};
	return (true);
}

size_t
smlm_required(const smlm_config_t *cfg, smlm_memory_class cls)
{
	smlm_layout_t layout;

	if (cfg == NULL || !smlm_engine_layout(cfg, SIZE_MAX, &layout))
		return (SIZE_MAX);
	switch (cls) {
	case SMLM_MEMORY_FAST:
		return (layout.fast);
	case SMLM_MEMORY_NORMAL:
		return (layout.normal);
	case SMLM_MEMORY_DMA:
		return (layout.dma);
	default:
		return (SIZE_MAX);
	}
}

/*
 * The first row of the refusals of smlm_init() but its null out, and the
 * layout of cfg.  queue_records is not checked while no queue is configured.
 */
static smlm_err
check_config(const smlm_config_t *cfg, smlm_layout_t *layout)
{
	uint32_t records;

	if (cfg == NULL || cfg->apps == 0)
		return (SMLM_ERR_CONFIG);
	records = cfg->queue_records;
	if (cfg->queues != 0 && (records == 0 || (records & (records - 1))))
		return (SMLM_ERR_CONFIG);
	if (cfg->service_cap != 0 &&
	    (cfg->service_cap < SMLM_ISA_MAXSTEP || cfg->period == 0))
		return (SMLM_ERR_CONFIG);
	if (cfg->period > SMLM_CLOCK_END || (cfg->options & ~(uint32_t)OPTIONS))
		return (SMLM_ERR_CONFIG);
	if (!smlm_device_tables_whole(cfg) ||
	    !smlm_engine_layout(cfg, SIZE_MAX, layout))
		return (SMLM_ERR_CONFIG);
	return (SMLM_OK);
}

static smlm_err
check_port(const smlm_port_t *port)
{
	if (port == NULL || port->now == NULL || port->alarm == NULL)
		return (SMLM_ERR_PORT);
	if (port->tick_hz < TICK_HZ_MIN || port->tick_hz > TICK_HZ_MAX)
		return (SMLM_ERR_PORT);
	return (SMLM_OK);
}

/*
 * Sorts the arenas by class into by_class, leaving a class with no arena
 * null; refuses a set that is not one NORMAL arena and at most one of each
 * other class, with a DMA arena if the configuration reserves in DMA.
 */
static smlm_err
classify(const smlm_arena_t arenas[], size_t count, const smlm_config_t *cfg,
    const smlm_arena_t *by_class[CLASSES])
{
	smlm_memory_class cls;

	if (arenas == NULL)
		count = 0;
	if (count > CLASSES)
		return (SMLM_ERR_ARENA_CLASS);
	for (size_t i = 0; i < count; i++) {
		cls = arenas[i].memory_class;
		if (cls < SMLM_MEMORY_FAST || cls > SMLM_MEMORY_DMA ||
		    by_class[cls - 1] != NULL)
			return (SMLM_ERR_ARENA_CLASS);
		by_class[cls - 1] = &arenas[i];
	}
	if (by_class[SMLM_MEMORY_NORMAL - 1] == NULL ||
	    (cfg->dma_bytes != 0 && by_class[SMLM_MEMORY_DMA - 1] == NULL))
		return (SMLM_ERR_ARENA_CLASS);
	return (SMLM_OK);
}

static smlm_err
check_align(const smlm_arena_t *by_class[CLASSES])
{
	uintptr_t base;

	for (size_t i = 0; i < CLASSES; i++) {
		if (by_class[i] == NULL)
			continue;
		base = (uintptr_t)by_class[i]->base;
		if (base == 0 || base % SMLM_ARENA_ALIGN != 0)
			return (SMLM_ERR_ARENA_ALIGN);
	}
	return (SMLM_OK);
}

/*
 * Whether two ranges have a byte in common; an empty range has none.  No
 * branch: the build's profile would count which range is the lower, which
 * differs between hosts, and the firmware compiled from it would differ too.
 */
static bool
shares_byte(range_t a, range_t b)
{
	return ((a.start < a.end) & (b.start < b.end) & (a.start < b.end) &
	    (b.start < a.end));
}

/* The bytes of an object of the host's; one that wraps reaches the top. */
static range_t
object_range(const void *object, size_t bytes)
{
	range_t range = { .start = (uintptr_t)object };

	if (ckd_add(&range.end, range.start, bytes))
		range.end = UINTPTR_MAX;
	return (range);
}

/*
 * Refuses an arena that wraps, that shares a byte with another arena or
 * with what the host passed to the call, or that holds the port's ctx:
 * from the return the arenas are the engine's, and these are the host's.
 * arenas, cfg, port and out are the host's own objects; ctx is from the
 * copy of the port.
 */
static smlm_err
check_overlap(const smlm_arena_t *by_class[CLASSES],
    const smlm_arena_t arenas[], size_t count, const smlm_config_t *cfg,
    const smlm_port_t *port, const void *ctx, smlm_engine_t **out)
{
	range_t ranges[CLASSES], hosts[5];
	size_t n;

	n = 0;
	for (size_t i = 0; i < CLASSES; i++) {
		if (by_class[i] == NULL)
			continue;
		ranges[n].start = (uintptr_t)by_class[i]->base;
		if (ckd_add(&ranges[n].end, ranges[n].start,
		    by_class[i]->bytes))
			return (SMLM_ERR_ARENA_OVERLAP);
		n++;
	}
	hosts[0] = object_range(arenas, count * sizeof(arenas[0]));
	hosts[1] = object_range(cfg, sizeof(*cfg));
	hosts[2] = object_range(port, sizeof(*port));
	hosts[3] = object_range(out, sizeof(*out));
	hosts[4] = object_range(ctx, 1);
	for (size_t i = 0; i < n; i++) {
		for (size_t j = i + 1; j < n; j++)
			if (shares_byte(ranges[i], ranges[j]))
				return (SMLM_ERR_ARENA_OVERLAP);
		for (size_t j = 0; j < sizeof(hosts) / sizeof(hosts[0]); j++)
			if (shares_byte(ranges[i], hosts[j]))
				return (SMLM_ERR_ARENA_OVERLAP);
	}
	return (SMLM_OK);
}

/*
 * Whether one of the arenas, none of which wraps, holds a byte of the object.
 */
static bool
in_an_arena(const smlm_arena_t *by_class[CLASSES], const void *object,
    size_t bytes)
{
	for (size_t i = 0; i < CLASSES; i++)
		if (by_class[i] != NULL &&
		    shares_byte(object_range(by_class[i]->base,
		    by_class[i]->bytes), object_range(object, bytes)))
			return (true);
	return (false);
}

/*
 * Whether an arena holds a byte of an entry or of what it names, or its state points
 * into one.
 */
static bool
device_in_an_arena(const smlm_arena_t *by_class[CLASSES],
    const smlm_device_t *device)
{
	const smlm_kind_t *kind = device->kind;
	uint32_t ranges = 0;

	for (uint32_t i = 0; i < kind->parameter_count; i++)
		ranges += smlm_device_ranges(device, i);
	return (in_an_arena(by_class, device, sizeof(*device)) ||
	    in_an_arena(by_class, (const void *)device->calls,
	    kind->operation_count * sizeof(device->calls[0])) ||
	    in_an_arena(by_class, device->scopes, device->scopes == NULL ? 0 :
	    kind->operation_count * sizeof(device->scopes[0])) ||
	    in_an_arena(by_class, device->state, 1) ||
	    in_an_arena(by_class, device->ready, device->ready == NULL ? 0 :
	    device->places * sizeof(device->ready[0])) ||
	    in_an_arena(by_class, device->name,
	    smlm_name_bytes(device->name) + 1) ||
	    in_an_arena(by_class, device->admits,
	    ranges * sizeof(device->admits[0])) ||
	    in_an_arena(by_class, device->range_counts,
	    device->range_counts == NULL ? 0 : kind->parameter_count) ||
	    in_an_arena(by_class, device->ends, device->end_count));
}

/* Whether an arena holds a byte of the board's table or of what it names. */
static bool
board_in_an_arena(const smlm_arena_t *by_class[CLASSES],
    const smlm_board_t *board)
{
	const smlm_unit_t *unit;

	if (in_an_arena(by_class, board, sizeof(*board)))
		return (true);
	for (uint32_t i = 0; i < board->unit_count; i++) {
		unit = &board->units[i];
		if (in_an_arena(by_class, unit, sizeof(*unit)))
			return (true);
		for (uint32_t j = 0; j < unit->pin_count; j++)
			if (in_an_arena(by_class, &unit->pins[j],
			    sizeof(unit->pins[j])))
				return (true);
	}
	for (uint32_t i = 0; i < board->device_count; i++)
		if (device_in_an_arena(by_class, &board->devices[i]))
			return (true);
	return (false);
}

/*
 * Refuses the table of kinds and the board's where an arena holds a byte of
 * one or of what an entry names, or an entry's state points into one: the engine
 * keeps them by reference.  The tables are whole, and are taken entry by entry, so
 * no size here wraps.
 */
static smlm_err
check_tables_apart(const smlm_arena_t *by_class[CLASSES],
    const smlm_config_t *cfg)
{
	const smlm_kind_t *kind;

	for (uint32_t i = 0; i < cfg->kind_count; i++) {
		kind = &cfg->kinds[i];
		if (in_an_arena(by_class, kind, sizeof(*kind)) ||
		    in_an_arena(by_class, kind->operations,
		    kind->operation_count * sizeof(kind->operations[0])) ||
		    in_an_arena(by_class, kind->parameters,
		    kind->parameter_count * sizeof(kind->parameters[0])))
			return (SMLM_ERR_ARENA_OVERLAP);
	}
	return (cfg->board != NULL && board_in_an_arena(by_class, cfg->board) ?
	    SMLM_ERR_ARENA_OVERLAP : SMLM_OK);
}

/*
 * The bytes the arena of class cls must hold when the host supplies the
 * arenas in by_class, a set classify() admitted: without a FAST arena,
 * NORMAL holds what FAST would.
 */
static size_t
arena_need(const smlm_arena_t *by_class[CLASSES], const smlm_layout_t *layout,
    smlm_memory_class cls)
{
	switch (cls) {
	case SMLM_MEMORY_FAST:
		return (layout->fast);
	case SMLM_MEMORY_NORMAL:
		return (by_class[SMLM_MEMORY_FAST - 1] != NULL ? layout->normal :
		    layout->normal_and_fast);
	default:
		return (layout->dma);
	}
}

static smlm_err
check_size(const smlm_arena_t *by_class[CLASSES], const smlm_layout_t *layout)
{
	for (size_t i = 0; i < CLASSES; i++)
		if (by_class[i] != NULL && by_class[i]->bytes <
		    arena_need(by_class, layout, (smlm_memory_class)(i + 1)))
			return (SMLM_ERR_ARENA_SIZE);
	return (SMLM_OK);
}

/*
 * Sizes the arenas from the same checks and figures smlm_init() uses, so
 * an arena of the size given passes ARENA_SIZE.
 */
smlm_err
smlm_size_arenas(smlm_arena_t arenas[], size_t count, const smlm_config_t *cfg)
{
	const smlm_arena_t *by_class[CLASSES] = { NULL, NULL, NULL };
	smlm_layout_t layout;
	smlm_err err;

	err = check_config(cfg, &layout);
	if (err == SMLM_OK)
		err = classify(arenas, count, cfg, by_class);
	if (err != SMLM_OK)
		return (err);
	for (size_t i = 0; i < count; i++)
		arenas[i].bytes = arena_need(by_class, &layout,
		    arenas[i].memory_class);
	return (SMLM_OK);
}

smlm_err
smlm_init(smlm_engine_t **out, const smlm_arena_t arenas[], size_t count,
    const smlm_config_t *cfg, const smlm_port_t *port)
{
	const smlm_arena_t *by_class[CLASSES] = { NULL, NULL, NULL };
	smlm_arena_t descriptors[CLASSES];
	smlm_config_t config;
	smlm_layout_t layout;
	smlm_port_t ports;
	smlm_engine_t *e;
	uint8_t *base;
	smlm_err err;

	/*
	 * The checks read copies of the host's structures, and the engine is
	 * written from the copies, so what it keeps is what was checked.  A
	 * count above CLASSES is refused before a descriptor is read.
	 */
	if (cfg != NULL)
		config = *cfg;
	if (port != NULL)
		ports = *port;
	if (arenas != NULL && count <= CLASSES)
		for (size_t i = 0; i < count; i++)
			descriptors[i] = arenas[i];

	err = out == NULL ? SMLM_ERR_CONFIG :
	    check_config(cfg != NULL ? &config : NULL, &layout);
	if (err == SMLM_OK)
		err = check_port(port != NULL ? &ports : NULL);
	if (err == SMLM_OK)
		err = classify(arenas != NULL ? descriptors : NULL, count,
		    &config, by_class);
	if (err == SMLM_OK)
		err = check_align(by_class);
	if (err == SMLM_OK)
		err = check_overlap(by_class, arenas, count, cfg, port,
		    ports.ctx, out);
	if (err == SMLM_OK)
		err = check_tables_apart(by_class, &config);
	if (err == SMLM_OK)
		err = check_size(by_class, &layout);
	if (err != SMLM_OK)
		return (err);

	base = by_class[SMLM_MEMORY_NORMAL - 1]->base;
	/* The toolchain or the port supplies memset. */
	__builtin_memset(base, 0, layout.tables_end);
	e = (void *)base;
	e->config = config;
	/* Member by member, so no padding of the host's reaches the arena. */
	e->port.ctx = ports.ctx;
	e->port.now = ports.now;
	e->port.alarm = ports.alarm;
	e->port.trace = ports.trace;
	e->port.poll = ports.poll;
	e->port.tick_hz = ports.tick_hz;
#ifndef SMLM_ENGINE_SEED_CHANCE_UNHEARD
	e->port.chance = ports.chance;
#else
	/* Seeded fault: every engine draws alike. */
#endif
	e->poll_point.port = &e->port;
	for (size_t i = 0; i < CLASSES; i++)
		if (by_class[i] != NULL)
			e->arenas[i] = (smlm_space_t){ .base = by_class[i]->base,
			    .bytes = by_class[i]->bytes };
	e->arenas[SMLM_MEMORY_NORMAL - 1].used = layout.tables_end;
	e->room[SMLM_MEMORY_FAST - 1] = config.fast_bytes;
	e->room[SMLM_MEMORY_NORMAL - 1] = config.normal_bytes;
	e->room[SMLM_MEMORY_DMA - 1] = config.dma_bytes;
	e->apps = (void *)(base + layout.apps_at);
	e->bound = (smlm_bound_t){ .board = config.board };
	e->watches = (smlm_watches_t){ .bound = &e->bound,
	    .source = watch_source(e) };
	/* Zeroed as well, so every ring is empty. */
	e->rings = base + layout.rings_at;
	e->ring_bytes = layout.ring_bytes;
	e->period = smlm_period_first(config.period);
	e->mandatory.halting = config.apps;
	init_sched(e, (void *)(base + layout.books_at),
	    (void *)(base + layout.sources_at));
	/* Zeroed with the tables as well, so no app slot has an entry. */
	e->timers.entries = (void *)(base + layout.timers_at);
	e->timers.firsts = smlm_due_times(base + layout.firsts_at, config.apps);
	*out = e;
	/*
	 * The trace starts here, so a refused init has none (tracker
	 * trace_failed_init).  The build identifier is 0, which names no
	 * build: this runtime defines none.
	 */
	smlm_trace_writer_init(&e->trace, ports.trace, ports.ctx);
	SMLM_TRACE_WRITE(&e->trace, init, e->fuel, SMLM_IMAGE_COST_PROFILE,
	    &ports, &config, arena_classes(by_class), 0);
	write_result(e, SMLM_OK);
	return (SMLM_OK);
}

/* The set of arena classes the host supplied: bit c for class code c. */
static uint32_t
arena_classes(const smlm_arena_t *by_class[CLASSES])
{
	uint32_t set = 0;

	for (uint32_t i = 0; i < CLASSES; i++)
		if (by_class[i] != NULL)
			set |= 1u << (i + 1);
	return (set);
}

/* The result record of a host call other than smlm_run. */
static void
write_result(smlm_engine_t *e, smlm_err code)
{
	SMLM_TRACE_WRITE(&e->trace, result, e->fuel,
	    &(smlm_trace_result_fields_t){ .code = (uint32_t)code });
}

/* The number of the source of timers, which follows those of the queues. */
static uint32_t
timer_source(const smlm_engine_t *e)
{
	return (e->config.queues);
}

/* The number of the source of the devices' signals, the last one. */
static uint32_t
watch_source(const smlm_engine_t *e)
{
	return (timer_source(e) + 1);
}

/*
 * Sets up the scheduler over every app slot, in slot order, with the cost
 * profile's constants: each app of weight 1 and no cap, with no process slot
 * until a load gives it some, and the service sources, none ready, whose ready
 * bits are at sources.  check_config() has
 * checked the service cap against the rules smlm_sched_init() applies and the
 * other values are constants, so it cannot refuse.
 */
static void
init_sched(smlm_engine_t *e, smlm_sched_app_t *books, uint32_t *sources)
{
	const smlm_sched_config_t cfg = {
		.quantum = SMLM_ENGINE_TURN,
		.maxstep = SMLM_ISA_MAXSTEP,
		.single_step =
		    (e->config.options & SMLM_OPTION_SINGLE_STEP) != 0,
		.turns_in_place =
		    (e->config.options & SMLM_OPTION_SINGLE_STEP) == 0,
	};

	for (uint32_t i = 0; i < e->config.apps; i++)
		books[i] = (smlm_sched_app_t){ .weight = 1 };
	e->service = (smlm_sched_service_t){ .cap = e->config.service_cap,
	    .sources = { .count = watch_source(e) + 1, .ready = sources } };
	if (!smlm_sched_init(&e->sched, &cfg, books, e->config.apps,
	    &e->service))
		__builtin_trap();
}

/* The space that holds class cls: NORMAL's for FAST without a FAST arena. */
static smlm_space_t *
space_of(smlm_engine_t *e, smlm_memory_class cls)
{
	if (cls == SMLM_MEMORY_FAST && e->arenas[cls - 1].base == NULL)
		cls = SMLM_MEMORY_NORMAL;
	return (&e->arenas[cls - 1]);
}

/*
 * Takes bytes, a multiple of SMLM_ARENA_ALIGN, from the front of what is
 * free in space, and clears them; NULL when that much is not free.  The
 * caller has checked the room of the class, which never passes what is
 * free, so NULL means a mark that disagrees with the rooms: the space is
 * not written past its end even then.
 */
static void *
take(smlm_space_t *space, size_t bytes)
{
	uint8_t *at;

	if (bytes > space->bytes - space->used)
		return (NULL);
	at = space->base + space->used;
#ifndef SMLM_ENGINE_SEED_GRANT_UNCLEARED
	/* Seeded fault: without this, a block holds what lay there. */
	__builtin_memset(at, 0, bytes);
#endif
	space->used += bytes;
	return (at);
}

void *
smlm_engine_lend(smlm_engine_t *e, size_t bytes)
{
	const smlm_space_t *space = space_of(e, SMLM_MEMORY_NORMAL);
	uint8_t *at;

#ifndef SMLM_ENGINE_SEED_LENT_UNCHECKED
	/* Seeded fault: without this, a row lies past what the class has left. */
	if (bytes > e->room[SMLM_MEMORY_NORMAL - 1] - e->lent)
		return (NULL);
#endif
	/* As in take(), not reached: the room never passes what is free. */
	if (bytes > space->bytes - space->used - e->lent)
		return (NULL);
	at = space->base + space->used + e->lent;
#ifndef SMLM_ENGINE_SEED_LENT_UNCLEARED
	/* Seeded fault: without this, a row holds what lay there. */
	__builtin_memset(at, 0, bytes);
#endif
	e->lent += bytes;
	return (at);
}

/* The first slot without an app, or the count of the slots. */
static size_t
free_slot(const smlm_engine_t *e)
{
	size_t slot = 0;

	while (slot < e->config.apps && e->apps[slot].code != NULL)
		slot++;
	return (slot);
}

/* The slot of the app; that of number 0 is one that no engine has. */
static uint32_t
slot_of(smlm_app_id_t app)
{
	return (app.number - 1);
}

uint32_t
smlm_engine_apps(const smlm_engine_t *e)
{
	return ((uint32_t)free_slot(e));
}

smlm_err
smlm_engine_takes_app(const smlm_engine_t *e)
{
	/* An app added to a started engine is later work. */
	if (e->started)
		return (SMLM_ERR_UNSUPPORTED);
	return (free_slot(e) == e->config.apps ? SMLM_ERR_APPS : SMLM_OK);
}

/*
 * Whether what e has left holds demand, which then becomes whole units of
 * SMLM_ARENA_ALIGN: what it takes.
 */
static bool
holds(const smlm_engine_t *e, smlm_demand_t *demand)
{
	const size_t room = e->room[SMLM_MEMORY_NORMAL - 1];
	uint64_t fast = 0, kept = 0, scratch = 0;

	/* The rows are whole units already, as they were lent. */
	if (!grow(&fast, demand->fast, e->room[SMLM_MEMORY_FAST - 1]) ||
	    demand->rows > room ||
	    !grow(&kept, demand->normal, room - demand->rows) ||
	    !grow(&scratch, demand->scratch, room - demand->rows - (size_t)kept))
		return (false);
	*demand = (smlm_demand_t){ .rows = demand->rows, .fast = (size_t)fast,
	    .normal = (size_t)kept, .scratch = (size_t)scratch };
	return (true);
}

bool
smlm_engine_holds(const smlm_engine_t *e, const smlm_demand_t *demand)
{
	smlm_demand_t whole = *demand;

	return (holds(e, &whole));
}

smlm_err
smlm_engine_load(smlm_engine_t *e, smlm_demand_t *demand,
    smlm_fill_t *fill, void *ctx)
{
	smlm_space_t *fast_space, *normal_space;
	smlm_admitted_t admitted;
	size_t fast_mark, normal_mark, slot;
	smlm_grant_t grant;
	smlm_err err;

	err = smlm_engine_takes_app(e);
	if (err != SMLM_OK)
		return (err);
	/* The whole demand is checked before anything is taken. */
	slot = free_slot(e);
	if (!holds(e, demand))
		return (SMLM_ERR_MEMORY);

	/*
	 * The marks are taken before either block, so giving back to them
	 * is right whether FAST has its own space or shares NORMAL's.  The
	 * working memory is taken last, so that keeping the rest gives back
	 * the end of NORMAL's space alone.
	 */
	fast_space = space_of(e, SMLM_MEMORY_FAST);
	normal_space = space_of(e, SMLM_MEMORY_NORMAL);
	fast_mark = fast_space->used;
	normal_mark = normal_space->used;
#ifndef SMLM_ENGINE_SEED_ROWS_UNASSERTED
	/* The rows stand where they were lent, and no others are there. */
	if (demand->rows != e->lent)
		__builtin_trap();
#endif
	normal_space->used += demand->rows;
	e->lent = 0;
	grant.normal = take(normal_space, demand->normal);
	grant.fast = take(fast_space, demand->fast);
	grant.scratch = take(normal_space, demand->scratch);
	admitted = (smlm_admitted_t){ .code = NULL };
	if (grant.normal != NULL && grant.fast != NULL && grant.scratch != NULL)
		err = fill(ctx, &grant, &admitted);
	else
		err = SMLM_ERR_MEMORY;
	/* A fill that names no code has loaded nothing: the slot shows it. */
	if (err == SMLM_OK && admitted.code == NULL)
		err = SMLM_ERR_IMAGE;
	if (err != SMLM_OK) {
#ifndef SMLM_ENGINE_SEED_KEEP_MARKS
		/* Seeded fault: without this, a refused load keeps its blocks. */
		fast_space->used = fast_mark;
		normal_space->used = normal_mark;
#else
		(void)fast_mark;
		(void)normal_mark;
#endif
		return (err);
	}
	normal_space->used -= demand->scratch;
	e->room[SMLM_MEMORY_FAST - 1] -= demand->fast;
	e->room[SMLM_MEMORY_NORMAL - 1] -= demand->rows + demand->normal;
	e->apps[slot].code = admitted.code;
	e->apps[slot].peers = admitted.peers;
	e->apps[slot].marks = admitted.marks;
	e->apps[slot].given_heap_bytes = admitted.given_heap_bytes;
	if (admitted.peers != NULL) {
		admitted.peers->app = (uint32_t)slot;
		admitted.peers->sched = &e->sched;
		admitted.peers->clock = &e->clock;
		admitted.peers->tick_hz = e->port.tick_hz;
		admitted.peers->chance = e->port.chance;
		admitted.peers->timers = &e->timers;
		admitted.peers->timer_source = timer_source(e);
		admitted.peers->watches = &e->watches;
	}
	e->timers.entries[slot] = admitted.timers;
	if (admitted.held != NULL)
		smlm_bound_commit(admitted.held);
	/* The slot was empty, so its books have no process slot yet. */
	if (!smlm_sched_give_slots(&e->sched, (uint32_t)slot, admitted.count,
	    admitted.ready))
		__builtin_trap();
	return (SMLM_OK);
}

bool
smlm_engine_overlaps(const smlm_engine_t *e, const void *bytes, size_t size)
{
	range_t image;

	image.start = (uintptr_t)bytes;
	if (ckd_add(&image.end, image.start, size))
		return (true);
	for (size_t i = 0; i < CLASSES; i++)
		if (shares_byte(image, object_range(e->arenas[i].base,
		    e->arenas[i].bytes)))
			return (true);
	return (false);
}

bool
smlm_engine_has_fast(const smlm_engine_t *e)
{
	return (e->config.fast_bytes != 0);
}

uint32_t
smlm_engine_tick_hz(const smlm_engine_t *e)
{
	return (e->port.tick_hz);
}

const smlm_kind_t *
smlm_engine_kinds(const smlm_engine_t *e, uint32_t *count)
{
	*count = e->config.kind_count;
	return (e->config.kinds);
}

smlm_bound_t *
smlm_engine_bound(smlm_engine_t *e)
{
	return (&e->bound);
}

void
smlm_engine_refused(smlm_engine_t *e, const smlm_device_refusal_t *refusal)
{
	e->refusal = *refusal;
#ifndef SMLM_ENGINE_SEED_LENT_KEPT
	/* Seeded fault: without this, the next load's rows lie behind these. */
	e->lent = 0;
#endif
}

void
smlm_health(const smlm_engine_t *e, smlm_health_report_t *out)
{
	*out = (smlm_health_report_t){ .refusal = e->refusal };
}

/* Whether slot slot of a running app has no process and is to have one again. */
static bool
begins_again(const smlm_peers_t *peers, uint32_t slot)
{
	return (!peers->halted &&
	    smlm_restarts_pending(peers->slots[slot].restarts));
}

/*
 * Whether the last process of the slot has ended and none has followed it.
 * Once a halt has visited a slot, the process there is the one that its app's
 * restart is to start, unless none has ever ended in it.
 */
static bool
has_ended(const smlm_engine_t *e, uint32_t app, uint32_t process)
{
	const smlm_app_slot_t *a = &e->apps[app];
	const smlm_process_slot_t *s = &a->peers->slots[process];

	/* A slot that a program spawns into may have had no process. */
	return (s->generation != 0 && (s->process == NULL ||
	    (a->peers->halted && process < a->visited)));
}

/*
 * How often a process has followed another in the slot: by the slot's own
 * restarts and by those of its app, one after each halt but the one that it is
 * in.
 */
static uint32_t
restarts_of(const smlm_peers_t *peers, const smlm_process_slot_t *s)
{
	const bool started = s < &peers->slots[peers->started];
	const uint32_t of_app = peers->generation -
	    (peers->halted && peers->generation > 0);
	const uint32_t own = s->restarts != NULL ? s->restarts->begun : 0;
	uint32_t count;

	/* The program begins the others, and none by a restart. */
	if (!started)
		return (0);
	if (ckd_add(&count, of_app, own))
		return (UINT32_MAX);
	return (count);
}

bool
smlm_health_app(const smlm_engine_t *e, smlm_app_id_t app,
    smlm_app_health_t *out)
{
	const uint32_t slot = slot_of(app);
	smlm_app_health_t health = { .state = SMLM_APP_ADMITTED };
	const smlm_peers_t *peers;

	if (smlm_engine_app(e, slot) == NULL)
		return (false);
	health.processes = smlm_engine_processes(e, slot);
	health.given_heap_bytes = e->apps[slot].given_heap_bytes;
	peers = e->apps[slot].peers;
	if (e->started || (peers != NULL && peers->halted))
		health.state = e->apps[slot].escalated ? SMLM_APP_ESCALATED :
		    SMLM_APP_STOPPED;
	health.quiet = !halt_under_way(e, slot);
	for (uint32_t i = 0; i < health.processes; i++) {
		if (e->started && (smlm_peer_live(peers, i) != NULL ||
		    begins_again(peers, i)))
			health.state = SMLM_APP_RUNNING;
		if (peers->slots[i].cleanup != 0)
			health.quiet = 0;
	}
	if (e->apps[slot].restarting)
		health.state = SMLM_APP_RESTARTING;
	*out = health;
	return (true);
}

/* The fault's name, as the instruction set has it. */
static const char *
fault_name(smlm_isa_fault_t fault)
{
#define FAULT_NAME(enumerator, name)	case enumerator: return (#name);
	switch (fault) {
	SMLM_ISA_FAULT_LIST(FAULT_NAME)
	}
#undef FAULT_NAME
	__builtin_trap();
}

/* What the process of a slot does, an SMLM_PROCESS_ constant. */
static uint32_t
process_state(const smlm_app_slot_t *a, uint32_t process)
{
	if ((a->restarting && process < a->peers->started) ||
	    begins_again(a->peers, process))
		return (SMLM_PROCESS_RESTARTING);
	return (smlm_peer_live(a->peers, process) == NULL ?
	    SMLM_PROCESS_STOPPED : SMLM_PROCESS_LIVE);
}

/*
 * The slot of a process whose last end can be told, or NULL: of none before the
 * first end of its slot, nor of one that its app's halt has still to end.
 */
static const smlm_process_slot_t *
slot_with_end(const smlm_engine_t *e, uint32_t app, uint32_t process)
{
	const smlm_app_slot_t *a = &e->apps[app];
	const smlm_process_slot_t *s = &a->peers->slots[process];

	if (has_ended(e, app, process) || (s->generation != 0 &&
	    process_state(a, process) == SMLM_PROCESS_LIVE))
		return (s);
	return (NULL);
}

bool
smlm_health_process(const smlm_engine_t *e, smlm_app_id_t app,
    uint32_t process, smlm_process_health_t *out)
{
	const uint32_t slot = slot_of(app);
	const smlm_process_slot_t *s;

	if (process >= smlm_engine_processes(e, slot))
		return (false);
	s = &e->apps[slot].peers->slots[process];
	*out = (smlm_process_health_t){ .class_index = s->class_index,
	    .state = process_state(&e->apps[slot], process),
	    .restarts = restarts_of(e->apps[slot].peers, s),
	    .faults = s->faults };
	if (slot_with_end(e, slot, process) == NULL)
		return (true);
	out->end = s->end.result == SMLM_ISA_RESULT_STOPPED ?
	    SMLM_END_STOPPED : SMLM_END_RETURNED;
	out->discarded = s->discarded;
	if (s->end.result == SMLM_ISA_RESULT_FAULTED) {
		out->end = SMLM_END_FAULTED;
		out->fault = fault_name(s->end.fault);
#ifndef SMLM_ENGINE_SEED_FAULT_PLACE
		/* Seeded fault: without this, every fault is at the start. */
		out->fault_at = s->end_pc;
#endif
	}
	return (true);
}

/* Fills callers with those that read finds in stack, and returns their count. */
static uint32_t
callers_in(smlm_callers_t read, const uint32_t *stack,
    uint32_t callers[SMLM_HEALTH_CALLERS])
{
	uint32_t count;

	smlm_callers_read(&read, stack, 0);
	count = smlm_callers_count(&read);
	for (uint32_t i = 0; i < count; i++)
		callers[i] = read.places[i];
	return (count);
}

uint32_t
smlm_health_callers(const smlm_engine_t *e, smlm_app_id_t app,
    uint32_t process, uint32_t callers[SMLM_HEALTH_CALLERS])
{
	const uint32_t slot = slot_of(app);
	const smlm_process_slot_t *s;

	if (process >= smlm_engine_processes(e, slot))
		return (0);
	s = slot_with_end(e, slot, process);
	if (s == NULL)
		return (0);
	/* What no clearing has passed is still in the stack. */
	return (callers_in(s->callers, s->stack, callers));
}

bool
smlm_health_place(const smlm_engine_t *e, smlm_app_id_t app, uint32_t process,
    smlm_place_t *out)
{
	const uint32_t slot = slot_of(app);
	const smlm_process_slot_t *s;

	if (process >= smlm_engine_processes(e, slot) ||
	    process_state(&e->apps[slot], process) != SMLM_PROCESS_LIVE)
		return (false);
	s = &e->apps[slot].peers->slots[process];
	*out = (smlm_place_t){ .at = smlm_process_pc(s->process).raw };
	out->caller_count = callers_in(
	    (smlm_callers_t){ .base = smlm_process_base(s->process).raw },
	    s->stack, out->callers);
	return (true);
}

bool
smlm_health_device(const smlm_engine_t *e, smlm_app_id_t app, uint32_t device,
    smlm_device_health_t *out)
{
	return (smlm_bound_device(&e->bound, slot_of(app), device, out));
}

/* Hands the driver of each device that a loaded app holds its binding's values. */
static void
configure_devices(const smlm_engine_t *e)
{
	const smlm_device_t *entry;

	for (const smlm_held_t *held = e->bound.first; held != NULL;
	    held = held->after) {
		entry = held->entry;
		entry->configure(entry->state, held->ready,
		    smlm_device_stores(entry) ? held->state : NULL,
		    smlm_held_values(held), smlm_held_strings(held), held->end);
	}
}

void
smlm_reset_devices(const smlm_engine_t *e)
{
	/* Before the start no device is configured, so none has a reset due. */
	if (!e->started)
		return;
#ifdef SMLM_ENGINE_SEED_RESET_OF_EVERY_ENTRY
	/* Seeded fault: an entry that nothing holds is reset too. */
	for (uint32_t d = 0; d < e->config.board->device_count; d++)
		e->config.board->devices[d].reset(
		    e->config.board->devices[d].state, 1);
	return;
#endif
	for (const smlm_held_t *held = e->bound.first; held != NULL;
	    held = held->after) {
#ifdef SMLM_ENGINE_SEED_RESET_OF_LENDERS
		/* Seeded fault: a device that has never lent is left as it is. */
		if (held->lent.length == 0)
			continue;
#endif
		held->entry->reset(held->state, held->end);
	}
}

const smlm_code_t *
smlm_engine_app(const smlm_engine_t *e, uint32_t slot)
{
	return (slot < e->config.apps ? e->apps[slot].code : NULL);
}

const smlm_peers_t *
smlm_engine_peers(const smlm_engine_t *e, uint32_t slot)
{
	return (slot < e->config.apps ? e->apps[slot].peers : NULL);
}

uint32_t
smlm_engine_processes(const smlm_engine_t *e, uint32_t slot)
{
	return (slot < e->config.apps ? e->sched.apps[slot].slots.count : 0);
}

uint32_t
smlm_engine_slots(const smlm_engine_t *e, uint32_t slot)
{
	const smlm_peers_t *peers = smlm_engine_peers(e, slot);

	return (peers != NULL ? peers->slot_count : 0);
}

bool
smlm_engine_ended(const smlm_engine_t *e, uint32_t slot, uint32_t process,
    smlm_call_t *end, const uint32_t **stack)
{
	const smlm_process_slot_t *s;

	if (process >= smlm_engine_processes(e, slot))
		return (false);
	s = &e->apps[slot].peers->slots[process];
	if (!has_ended(e, slot, process))
		return (false);
	*end = s->end;
	*stack = s->stack;
	return (true);
}

bool
smlm_engine_oldest_item(const smlm_engine_t *e, uint32_t slot, uint32_t process,
    uint64_t *age)
{
	const smlm_process_slot_t *s;
	uint64_t arrival;

	if (process >= smlm_engine_processes(e, slot))
		return (false);
	s = &e->apps[slot].peers->slots[process];
	if (s->process == NULL || s->inbox == NULL ||
	    !smlm_registrations_oldest_item(&s->inbox->registrations,
	    &s->inbox->mailbox, &arrival))
		return (false);
	*age = e->clock - arrival;
	return (true);
}

uint64_t
smlm_engine_served(const smlm_engine_t *e, uint32_t slot)
{
	return (slot < e->config.apps ? e->apps[slot].served : 0);
}

uint32_t
smlm_engine_overruns(const smlm_engine_t *e)
{
	return (e->overruns);
}

uint64_t
smlm_engine_mandatory(const smlm_engine_t *e, uint32_t slot)
{
	return (slot < e->config.apps ? e->apps[slot].mandatory : 0);
}

void
smlm_engine_set_turns_in_place(smlm_engine_t *e, bool in_place)
{
	e->sched.config.turns_in_place = in_place &&
	    !e->sched.config.single_step;
}

const smlm_sched_t *
smlm_engine_scheduler(const smlm_engine_t *e)
{
	return (&e->sched);
}

/*
 * Activates the loaded apps but those that were stopped: each
 * one's processes become ready.  The loads reserved and
 * started everything the apps need, so nothing here can fail and no app
 * is half started.  A second call finds nothing to activate.
 */
smlm_err
smlm_start(smlm_engine_t *e)
{
	SMLM_TRACE_WRITE(&e->trace, start, e->fuel);
	if (!e->started) {
		e->started = true;
		configure_devices(e);
		for (uint32_t i = 0; i < e->config.apps; i++)
			for (uint32_t p = 0; p < smlm_engine_processes(e, i); p++)
				if (smlm_peer_live(e->apps[i].peers, p) != NULL)
					(void)smlm_sched_wake(&e->sched, i, p);
	}
	write_result(e, SMLM_OK);
	return (SMLM_OK);
}

/* Whether app has halted and a slot of it is still to be visited for that. */
static bool
halt_under_way(const smlm_engine_t *e, uint32_t app)
{
	const smlm_app_slot_t *a = &e->apps[app];

	return (a->peers != NULL && a->peers->halted &&
	    a->visited < smlm_engine_processes(e, app));
}

/*
 * Halts app, in constant work whatever processes it has: from here on nothing
 * reaches one of them, and each is ended by a tranche of the mandatory queue.
 * An app that has halted stays as it is, a halt under way included.  The halt
 * of an app that had started advances its generation.
 */
static void
halt(smlm_engine_t *e, uint32_t app)
{
	smlm_app_slot_t *a = &e->apps[app];

	/* An app that is loaded without processes has nothing to halt. */
	if (a->peers == NULL)
		return;
#ifndef SMLM_ENGINE_SEED_HALT_AGAIN
	/* Seeded fault: without this, a second stop visits every slot again. */
	if (a->peers->halted)
		return;
#endif
	a->peers->halted = true;
	a->empty = 0;
	/* Nothing has run before the start, so nothing is there to be ended. */
	a->visited = e->started ? 0 : smlm_engine_processes(e, app);
	if (e->started)
		a->peers->generation++;
	if (halt_under_way(e, app) && app < e->mandatory.halting)
		e->mandatory.halting = app;
}

smlm_err
smlm_stop(smlm_engine_t *e, smlm_app_id_t app)
{
	const uint32_t slot = slot_of(app);
	smlm_err err = SMLM_ERR_NO_APP;

	SMLM_TRACE_WRITE(&e->trace, stop_app, e->fuel,
	    &(smlm_trace_stop_app_fields_t){ .app = app.number });
	if (smlm_engine_app(e, slot) != NULL) {
		halt(e, slot);
#ifndef SMLM_ENGINE_SEED_STOP_KEEPS_RESTART
		/* Seeded fault: without this, a stopped app starts again. */
		e->apps[slot].restarting = false;
#endif
		err = SMLM_OK;
	}
	write_result(e, err);
	return (err);
}

/*
 * A run in progress, the scheduler's environment: the reason a poll found,
 * its own or a worker's, and whether the alarm of its deadline is still to be
 * armed, which a run without one never owes.
 */
typedef struct {
	smlm_engine_t	*e;
	smlm_turns_t	 turns;		/* what the interpreter's call is lent */
	smlm_fuel_t	 quantum;	/* of the call's turn, the units already
					   counted taken off */
	uint64_t	 deadline;
	uint32_t	 reason;	/* ENDED, STOP or DEADLINE */
	bool		 alarm_owed;
} run_t;

static void		 pay_ordinary(run_t *run, uint32_t source, uint32_t app,
			    uint32_t cost, uint32_t subject);

/*
 * An observation.  It reads the port's clock once, keeps the larger of the
 * reading and the clock value, at most SMLM_CLOCK_END, and says whether that
 * enters a later period, for which it divides only when the value has reached
 * the end of the current one; the scheduler then restores the allowances.
 * Then it admits, in queue order, what each queue's producer has published, by
 * one load of the ring's published index; and it wakes the source of timers
 * once the first due time has come, by one comparison.  Last it reads the
 * ready flag of each device that an app holds, and wakes the source of their
 * signals if a watch is owed one.  It processes nothing.  Its trace records
 * are written in that order: the reading as the port gave it, the period when
 * it enters one, and for each queue that admitted any its count and then each
 * record.
 */
static bool
observe(void *ctx)
{
	run_t *run = ctx;
	smlm_engine_t *e = run->e;
	uint64_t reading;
	bool entered;

	reading = e->port.now(e->port.ctx);
	SMLM_TRACE_WRITE(&e->trace, observe, e->fuel,
	    &(smlm_trace_observe_fields_t){ .clock = reading });
	if (reading > SMLM_CLOCK_END)
		reading = SMLM_CLOCK_END;
	if (reading > e->clock)
		e->clock = reading;
	entered = smlm_period_advance(&e->period, e->clock);
	if (entered)
		count_overrun(e);
#ifndef SMLM_ENGINE_SEED_PERIOD_LATE
	/* Seeded fault: without this, the period follows the admissions. */
	if (entered)
		SMLM_TRACE_WRITE(&e->trace, period, e->fuel,
		    &(smlm_trace_period_fields_t){
		    .period = e->period.index });
#endif
	for (uint32_t q = 0; q < e->config.queues; q++)
		admit(e, q);
	if (e->clock >= smlm_timers_earliest(&e->timers))
		(void)smlm_sched_wake_source(&e->sched, timer_source(e));
	if (smlm_watches_observe(&e->watches))
		(void)smlm_sched_wake_source(&e->sched, watch_source(e));
#ifdef SMLM_ENGINE_SEED_PERIOD_LATE
	if (entered)
		SMLM_TRACE_WRITE(&e->trace, period, e->fuel,
		    &(smlm_trace_period_fields_t){
		    .period = e->period.index });
#endif
	return (entered);
}

/*
 * Counts the period that has ended, before the allowances are restored, if it
 * leaves work to a source and too little allowance for a service turn.  A turn
 * under way that can still pay a tranche was not held back by the cap.
 */
static void
count_overrun(smlm_engine_t *e)
{
#ifndef SMLM_ENGINE_SEED_OVERRUN_OF_ANY_PERIOD
	const smlm_sched_t *s = &e->sched;
	const bool serving = s->phase != SMLM_SCHED_NONE &&
	    s->turn.worker.kind == SMLM_SCHED_SOURCE;

	/* Seeded fault: without this, a period with room is counted too. */
	if (e->service.cap == 0 ||
	    e->service.allowance >= s->config.maxstep ||
	    (serving && s->turn.credit >= DEAREST_TRANCHE))
		return;
#endif
	if (e->service.sources.ready_count != 0 && e->overruns < UINT32_MAX)
		e->overruns++;
}

/*
 * Admits what queue's producer has published and writes the admission's
 * records: its count, then each record's bytes, unless it admitted none.
 */
static void
admit(smlm_engine_t *e, uint32_t queue)
{
	smlm_ring_t *ring = smlm_engine_ring(e, queue);
	uint32_t capacity = e->config.queue_records;
	uint32_t count;

	count = smlm_ring_admit(ring, capacity);
	if (count == 0)
		return;
	SMLM_TRACE_WRITE(&e->trace, admit, e->fuel,
	    &(smlm_trace_admit_fields_t){ .queue = queue, .count = count });
	for (uint32_t i = 0; i < count; i++)
		SMLM_TRACE_WRITE(&e->trace, record, e->fuel, queue,
		    smlm_ring_admitted(ring, capacity, count, i));
}

/*
 * The port's poll(), as the observer of the engine's polls: told what the run
 * has spent, which names the poll.  Its context is the poll point alone, so it
 * reads nothing of the process.
 */
static void
tell_port(void *ctx, smlm_fuel_t in_call)
{
	const poll_point_t *p = ctx;

	p->port->poll(p->port->ctx, p->spent + in_call.raw);
}

/*
 * The reader of the engine's stop flag, for its own polls and, lent to a call
 * of the interpreter, for the call's.
 */
static smlm_stop_reader_t
stop_reader(poll_point_t *p)
{
	return (smlm_stop_reader(&p->stop_flag,
	    p->port->poll != NULL ? tell_port : NULL, p));
}

/*
 * A stop that a poll found, once the fuel of the run's units is counted: it
 * is an intake, recorded with what the run has spent.
 */
static void
stop_found(run_t *run)
{
	smlm_engine_t *e = run->e;

	run->reason = SMLM_RUN_STOP;
	SMLM_TRACE_WRITE(&e->trace, stop, e->fuel,
	    &(smlm_trace_stop_fields_t){ .spent = e->poll_point.spent });
}

/*
 * The engine's poll: the reasons a poll returns for, in their order.  The end
 * of the engine's time and the deadline are those of the clock value of the
 * last observation, made at the entry or at the end of a turn.  Units can lie
 * between that and the poll while a turn is open, so the value can be older
 * than they are; the alarm ends the run in time.
 */
static bool
poll(void *ctx)
{
	run_t *run = ctx;
	smlm_engine_t *e = run->e;
	smlm_stop_reader_t stop = stop_reader(&e->poll_point);
	bool stopped = smlm_stop_poll(&stop, smlm_fuel(0));

	if (e->clock == SMLM_CLOCK_END) {
		run->reason = SMLM_RUN_ENDED;
	} else if (stopped) {
		stop_found(run);
	} else if (e->clock >= run->deadline) {
		run->reason = SMLM_RUN_DEADLINE;
	} else {
		return (false);
	}
	return (true);
}

/* Whether the mandatory queue has work: a halt is under way or a reset owed. */
static bool
mandatory(void *ctx)
{
	const run_t *run = ctx;
	const smlm_engine_t *e = run->e;

#ifdef SMLM_ENGINE_SEED_HALT_WAITS_FOR_FUEL
	/* Seeded fault: a halt waits until its app could pay for a tranche. */
	if (e->mandatory.halting < e->config.apps &&
	    e->sched.apps[e->mandatory.halting].deficit <
	    SMLM_SCHED_HALT_TRANCHE)
		return (false);
#endif
	return (e->mandatory.halting < e->config.apps ||
	    e->mandatory.first != NULL);
}

/*
 * Arms the alarm for the run's deadline, if it has one, once a run: call()
 * does so before the first call that hands out fuel, since the clock is not
 * read inside a turn, and the alarm alone ends the turn at the deadline.
 */
static void
arm(run_t *run)
{
	smlm_engine_t *e = run->e;

	if (!run->alarm_owed)
		return;
	e->port.alarm(e->port.ctx, run->deadline);
	run->alarm_owed = false;
}

/* Counts the fuel of units that the run committed. */
static void
count_spent(run_t *run, uint32_t spent)
{
	smlm_engine_t *e = run->e;

	/* The scheduler hands out no more than is left of the grant. */
	e->poll_point.spent += spent;
	if (ckd_add(&e->fuel, e->fuel, spent))
		e->fuel = UINT64_MAX;
}

/*
 * What the scheduler trusts of a call that ran out of fuel: it spent no more
 * than its quantum, and its next unit does not fit the rest and fits a step.
 */
static void
require_out_of_fuel(smlm_fuel_t quantum, smlm_fuel_t spent, smlm_fuel_t cost)
{
	if (spent.raw > quantum.raw || cost.raw <= quantum.raw - spent.raw ||
	    cost.raw > SMLM_ISA_MAXSTEP)
		__builtin_trap();
}

/*
 * The interpreter's call asks for its process's next turn (smlm_turns_t).  The
 * units of the turn that ends are counted first, so whatever is recorded of its
 * end names the fuel after them, and call() counts only what follows.
 */
static smlm_fuel_t
next_turn(void *ctx, smlm_fuel_t spent, smlm_fuel_t cost)
{
	run_t *run = ctx;
	smlm_fuel_t quantum;

	require_out_of_fuel(run->quantum, spent, cost);
	count_spent(run, spent.raw);
	run->quantum = smlm_fuel(run->quantum.raw - spent.raw);
	quantum = smlm_sched_next_turn(&run->e->sched, spent, cost);
	if (quantum.raw != 0)
		run->quantum = quantum;
	return (quantum);
}

/*
 * A tranche of the source of timers, whose first entry is due: charged to the
 * app of the entry, it serves it.  That leaves the entry later than the clock
 * or takes it out, so no entry is served twice between two observations.
 */
static void
timer_tranche(run_t *run)
{
	smlm_engine_t *e = run->e;
	const smlm_timer_entry_t entry = smlm_timers_first(&e->timers);
	smlm_app_slot_t *app = &e->apps[entry.app];
	const uint32_t slot = smlm_peers_timer_slot(app->peers,
	    smlm_engine_processes(e, entry.app), entry.number);

	pay_ordinary(run, timer_source(e), entry.app, SMLM_SCHED_TIMER_TRANCHE,
	    entry.number);
	/* A stop since has left the entry, which then does nothing. */
	if (smlm_peers_serve_timer(app->peers, slot, entry.number) &&
	    app->restarting)
		start_again(e, entry.app);
}

/*
 * Starts app again, whose wait is over, in constant work: every slot of it has
 * its next process prepared, and all of them live and are ready from here on.
 */
static void
start_again(smlm_engine_t *e, uint32_t app)
{
	smlm_app_slot_t *a = &e->apps[app];

	/* The wait begins once every slot is empty. */
	if (a->empty != smlm_engine_processes(e, app))
		__builtin_trap();
	a->restarting = false;
	a->peers->halted = false;
	if (!smlm_sched_wake_marked(&e->sched, app, &a->marks,
	    a->peers->started))
		__builtin_trap();
}

/*
 * Slot index of app, which has halted, is empty: the halt has visited it and
 * nothing of it is left to clean up.  Where the app is to start again, the
 * slot's next process is prepared, and the last slot of all starts the app's
 * wait.
 */
[[gnu::noinline]] static void
leave_empty(smlm_engine_t *e, uint32_t app, uint32_t index)
{
	smlm_app_slot_t *a = &e->apps[app];
#ifdef SMLM_ENGINE_SEED_CHARGED_TO_ALL
	smlm_restarts_t *own = a->peers->slots[index].restarts;

	/* Seeded fault: every slot is charged for the app's restart. */
	if (own != NULL && index != a->asker && own->held < own->limit)
		own->held++;
#endif
	a->empty++;
	if (!a->restarting)
		return;
#if defined(SMLM_ENGINE_SEED_LOST_BEGINS) || \
    defined(SMLM_RESTARTS_SEED_SPENT_APP_BEGINS)
	/* What the faults of those names meet: the app waits for ever. */
	if (!smlm_process_slot_can_begin(&a->peers->slots[index]))
		return;
#endif
	/* The program begins the others itself. */
	if (index < a->peers->started) {
		smlm_peers_prepare(a->peers, index);
		smlm_sched_mark(a->marks, index);
	}
#ifndef SMLM_ENGINE_SEED_WAIT_FROM_FIRST_EMPTY
	if (a->empty == smlm_engine_processes(e, app))
#else
	/* Seeded fault: the app's wait does not wait for every cleanup. */
	if (a->empty == 1)
#endif
		smlm_peers_wait_to_restart(a->peers, a->asker);
}

/*
 * A tranche of the source of the devices' signals: charged to the app that
 * holds the next device whose watch is owed a delivery, it delivers it.
 */
static void
watch_tranche(run_t *run)
{
	smlm_engine_t *e = run->e;
	const smlm_held_t *held = smlm_watches_take(&e->watches);

	pay_ordinary(run, watch_source(e), held->app, SMLM_SCHED_WATCH_TRANCHE,
	    (uint32_t)(held->entry - e->config.board->devices));
	smlm_peers_serve_watch(e->apps[held->app].peers, held);
}

/*
 * Counts the fuel of a tranche of source, about subject, in the account of the
 * app that it serves.
 */
static void
pay_ordinary(run_t *run, uint32_t source, uint32_t app, uint32_t cost,
    uint32_t subject)
{
	smlm_engine_t *e = run->e;
	uint64_t *account = &e->apps[app].served;

#ifdef SMLM_ENGINE_SEED_OTHER_ACCOUNT
	/* Seeded fault: every tranche is charged to the first app. */
	account = &e->apps->served;
#endif
	count_spent(run, cost);
	if (ckd_add(account, *account, cost))
		*account = UINT64_MAX;
	SMLM_TRACE_WRITE(&e->trace, tranche, e->fuel,
	    &(smlm_trace_tranche_fields_t){
	    .kind = SMLM_TRACE_TRANCHE_KIND_ORDINARY, .source = source,
	    .account = app, .cost = cost, .subject = subject });
}

/* Whether source, one of the engine's own, has a tranche to do. */
static bool
source_has_work(const smlm_engine_t *e, uint32_t source)
{
	return (source == timer_source(e) ?
	    e->clock >= smlm_timers_earliest(&e->timers) :
	    e->watches.count != 0);
}

/*
 * The call of source, that of timers or of the devices' signals: a tranche for
 * each entry that is due, or for each delivery that is owed, while they fit.
 * It spends at most one window, SMLM_ISA_POLL, behind the poll that precedes
 * every call, so it makes none of its own, and answers with the cost of the
 * next tranche where more are due.
 */
static smlm_sched_answer_t
serve_source(run_t *run, uint32_t source, smlm_fuel_t quantum)
{
	const smlm_engine_t *e = run->e;
	const bool timers = source == timer_source(e);
	const uint32_t cost = timers ? SMLM_SCHED_TIMER_TRANCHE :
	    SMLM_SCHED_WATCH_TRANCHE;
	const uint32_t most = quantum.raw < SMLM_ISA_POLL ? quantum.raw :
	    SMLM_ISA_POLL;
	uint32_t spent = 0;

	while (source_has_work(e, source)) {
		if (most - spent < cost)
			return ((smlm_sched_answer_t){
			    .kind = SMLM_SCHED_OUT_OF_FUEL,
			    .spent = smlm_fuel(spent),
			    .cost = smlm_fuel(cost) });
		if (timers)
			timer_tranche(run);
		else
			watch_tranche(run);
		spent += cost;
	}
	/* Whoever takes the last work of a source out leaves it not ready. */
	if (spent == 0)
		__builtin_trap();
	return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_WAITING,
	    .spent = smlm_fuel(spent) });
}

/*
 * Owes the reset of each of the devices of a process, whose first row is row and
 * which, a process of app, has just ended, behind those of the processes that
 * ended before it.
 */
static void
owe_resets(smlm_engine_t *e, uint32_t app, smlm_held_t *row)
{
	mandatory_t *m = &e->mandatory;

#ifdef SMLM_ENGINE_SEED_RESET_OF_FIRST_HOLDER
	/* Seeded fault: a device is reset for the first holder alone. */
	if (e->apps[app].mandatory >=
	    (uint64_t)row->devices * SMLM_SCHED_RESET_TRANCHE)
		return;
#else
	(void)app;
#endif
#ifdef SMLM_ENGINE_SEED_RESET_OF_SETTINGS
	/* Seeded fault: the end of a process resets the settings of its app. */
	for (const smlm_held_t *held = e->bound.first; held != NULL;
	    held = held->after)
		if (held->app == app && smlm_held_setting(held))
			held->entry->reset(held->state, held->end);
#endif
#ifdef SMLM_ENGINE_SEED_END_FORGOTTEN
	/* Seeded fault: an end takes the place of what is owed already. */
	m->first = NULL;
#endif
#ifdef SMLM_ENGINE_SEED_END_IN_FRONT
	/* Seeded fault: an end goes ahead of what is owed already. */
	row->next = m->first;
	m->next = row;
	m->first = row;
	return;
#endif
	row->next = NULL;
	if (m->first == NULL) {
		m->first = row;
		m->next = row;
	} else {
		m->last->next = row;
	}
	m->last = row;
}

/*
 * Ends the process of slot in app by the call end: from here on the slot owes
 * its cleanup, the resets of its devices are owed, which go first, and the due
 * time of the wait it was in is taken out.  Where its class restarts, what
 * follows is decided here: a restart, or the halt of the app, whose tranches
 * go ahead of the resets, for the app's restart or, if the slot has had its
 * share, for good.  An app that is to start again and loses a slot by this end
 * is stopped.
 */
static void
end_process(smlm_engine_t *e, uint32_t app, uint32_t index, smlm_call_t end)
{
	smlm_app_slot_t *a = &e->apps[app];
	const smlm_peers_t *peers = a->peers;
	smlm_process_slot_t *slot = &peers->slots[index];
	const bool ran = slot->starting == 0;
	smlm_after_end_t next = SMLM_AFTER_END_NOTHING;

#ifndef SMLM_ENGINE_SEED_DEADLINE_LEFT
	/* Seeded fault: without this, an entry outlives its process. */
#ifdef SMLM_ENGINE_SEED_SLEEP_LEFT
	/* Seeded fault: only the entry of a process with a mailbox goes. */
	if (slot->inbox != NULL)
#endif
	smlm_peers_remove_deadline(peers, index);
#endif
#ifdef SMLM_ENGINE_SEED_CALL_FOR_EACH_MARK
	/* Seeded fault: the end walks the marks and resets each scope's device. */
	for (smlm_innermost_t scope; slot->objects != NULL &&
	    smlm_scope_innermost(slot->objects, &scope) == SMLM_REGION_DONE;
	    smlm_scope_close(slot->objects))
		slot->held[scope.device]->entry->reset(
		    slot->held[scope.device]->state,
		    slot->held[scope.device]->end);
#endif
	smlm_peers_end(peers, index, end);
#ifdef SMLM_ENGINE_SEED_OTHER_END
	/* Seeded fault: an end is charged to the app's first process. */
	slot->end = (smlm_call_t){ 0 };
	peers->slots->end = end;
#endif
	if (slot->held != NULL)
		owe_resets(e, app, slot->held[0]);
	/* The app can start without a slot that a program spawns into. */
	if (index < peers->started && smlm_process_slot_retired(slot))
		a->lost = true;
	/* No app starts with the last generation, to which a halt adds one. */
	if (slot->restarts != NULL)
		next = smlm_restarts_end(slot->restarts, kind_of(end.result),
		    ran, e->clock, smlm_process_slot_retired(slot), a->lost ||
		    peers->generation >= SMLM_LAST_GENERATION - 1);
#ifndef SMLM_ENGINE_SEED_LOST_BEGINS
	/* Seeded fault: without this, the app waits for a retired slot. */
	if (a->restarting && a->lost)
		next = SMLM_AFTER_END_ESCALATION;
#endif
	if (next == SMLM_AFTER_END_APP_RESTART) {
		halt(e, app);
		a->restarting = true;
		a->asker = index;
	} else if (next == SMLM_AFTER_END_ESCALATION) {
		halt(e, app);
		a->restarting = false;
		a->escalated = true;
	}
}

/* What an end by result is to the policy of a class. */
static smlm_end_kind_t
kind_of(smlm_isa_result_t result)
{
	if (result == SMLM_ISA_RESULT_STOPPED)
		return (SMLM_END_KIND_HALT);
	return (result == SMLM_ISA_RESULT_FAULTED ? SMLM_END_KIND_FAULT :
	    SMLM_END_KIND_EXIT);
}

/*
 * Counts the fuel of a tranche of the mandatory queue, of one kind and about
 * subject, in the account of the app whose process made it due.
 */
static void
pay_mandatory(run_t *run, uint32_t app, uint32_t kind, uint32_t cost,
    uint32_t subject)
{
	smlm_engine_t *e = run->e;
	uint64_t *account = &e->apps[app].mandatory;

#ifdef SMLM_ENGINE_SEED_RESET_ACCOUNT
	/* Seeded fault: the tranche is counted as ordinary work. */
	account = &e->apps[app].served;
#endif
#ifdef SMLM_ENGINE_SEED_HALT_ACCOUNT
	/* Seeded fault: the first app pays for every halt. */
	if (kind == SMLM_TRACE_TRANCHE_KIND_HALT)
		account = &e->apps->mandatory;
#endif
	count_spent(run, cost);
	if (ckd_add(account, *account, cost))
		*account = UINT64_MAX;
	SMLM_TRACE_WRITE(&e->trace, tranche, e->fuel,
	    &(smlm_trace_tranche_fields_t){ .kind = kind, .account = app,
	    .cost = cost, .subject = subject });
}

/*
 * A tranche of the first halt under way: it visits the next process slot of
 * the app and ends the process that lives there, whose slot is ready from then
 * on for its cleanup, or drops the restart that the slot waits for, or finds
 * it empty.  Its work is constant but for the last visit of a halt, which
 * looks for the next app that has halted among the engine's app slots.
 */
[[gnu::noinline]] static void
halt_tranche(run_t *run)
{
	smlm_engine_t *e = run->e;
	const uint32_t app = e->mandatory.halting;
	const uint32_t index = e->apps[app].visited++;

	while (e->mandatory.halting < e->config.apps &&
	    !halt_under_way(e, e->mandatory.halting))
		e->mandatory.halting++;
	pay_mandatory(run, app, SMLM_TRACE_TRANCHE_KIND_HALT,
	    SMLM_SCHED_HALT_TRANCHE, index);
	if (e->apps[app].peers->slots[index].process == NULL) {
#ifndef SMLM_ENGINE_SEED_HALT_PASSES_WAITING
		/* Seeded fault: without this, a restart outlives its app's halt. */
		smlm_peers_cancel_restart(e->apps[app].peers, index);
#endif
		if (e->apps[app].peers->slots[index].cleanup == 0)
			leave_empty(e, app, index);
		return;
	}
	end_process(e, app, index,
	    (smlm_call_t){ .result = SMLM_ISA_RESULT_STOPPED });
	(void)smlm_sched_wake(&e->sched, app, index);
#ifdef SMLM_ENGINE_SEED_RESET_TWICE
	/* Seeded fault: the visit starts a reset that the end owes as well. */
	if (e->apps[app].peers->slots[index].held != NULL)
		e->apps[app].peers->slots[index].held[0]->entry->reset(
		    e->apps[app].peers->slots[index].held[0]->state, 1);
#endif
}

/*
 * A tranche that starts the reset of the next device of the process at the
 * front, and keeps nothing of it.  It is out of line, so that no other worker's
 * call pays for its frame, and the call of a driver stands in one function
 * however a build inlines.
 */
[[gnu::noinline]] static void
reset_tranche(run_t *run)
{
	smlm_engine_t *e = run->e;
	mandatory_t *m = &e->mandatory;
	const smlm_held_t *device = m->next;

	/* The last of a process says that no row of it follows. */
	if (device->devices == 1) {
		m->first = m->first->next;
		m->next = m->first;
	} else {
		m->next = device->after;
	}
#ifdef SMLM_ENGINE_SEED_ONE_RESET
	/* Seeded fault: a holder's end resets the first of its devices. */
	m->first = NULL;
#endif
	pay_mandatory(run, device->app, SMLM_TRACE_TRANCHE_KIND_RESET,
	    SMLM_SCHED_RESET_TRANCHE,
	    (uint32_t)(device->entry - e->config.board->devices));
#ifdef SMLM_ENGINE_SEED_RESET_OF_LENDERS
	/* The seeded fault of smlm_reset_devices(). */
	if (device->lent.length == 0)
		return;
#endif
	device->entry->reset(device->state, device->end);
#ifdef SMLM_ENGINE_SEED_PLACE_GIVEN_BACK
	/* Seeded fault: a holder's end gives the end of its place to another. */
	if (smlm_device_stores(device->entry))
		__builtin_memset((uint8_t *)device->state +
		    smlm_place_bytes(device->entry, smlm_held_values(device)) -
		    SMLM_ARENA_ALIGN, 0, SMLM_ARENA_ALIGN);
#endif
}

/*
 * The call of the mandatory queue: a tranche for each slot that a halt has
 * still to visit and then for each reset that is owed, while they fit, within
 * one window as in serve_source(), so that a stop is found between two windows.
 */
static smlm_sched_answer_t
do_mandatory(run_t *run, smlm_fuel_t quantum)
{
	const smlm_engine_t *e = run->e;
#ifndef SMLM_ENGINE_SEED_RESETS_UNPOLLED
	const uint32_t most = quantum.raw < SMLM_ISA_POLL ? quantum.raw :
	    SMLM_ISA_POLL;
#else
	/* Seeded fault: one call does them all, with no poll between. */
	const uint32_t most = quantum.raw;
#endif
	uint32_t spent = 0;

	while (mandatory(run)) {
		const bool halts = e->mandatory.halting < e->config.apps;
		const uint32_t cost = halts ? SMLM_SCHED_HALT_TRANCHE :
		    SMLM_SCHED_RESET_TRANCHE;

		if (most - spent < cost)
			return ((smlm_sched_answer_t){
			    .kind = SMLM_SCHED_OUT_OF_FUEL,
			    .spent = smlm_fuel(spent),
			    .cost = smlm_fuel(cost) });
		if (halts)
			halt_tranche(run);
		else
			reset_tranche(run);
		spent += cost;
	}
	return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_WAITING,
	    .spent = smlm_fuel(spent) });
}

/*
 * The cost of the next unit of the live process in slot, whose stack is clear:
 * a step of its argument's decode, or its first step.
 */
static uint32_t
cost_to_go_on(run_t *run, const smlm_process_slot_t *slot)
{
	smlm_stop_reader_t stop = stop_reader(&run->e->poll_point);

	if (slot->starting == SMLM_STARTING_ARGUMENT)
		return (SMLM_ISA_ARGUMENT_STEP);
	return (smlm_interpret(slot->process, smlm_fuel(0), &stop).needed.raw);
}

/*
 * The call of a slot whose process has begun where another ended: the units that
 * clear its stack, while they fit, within one window as in serve_source(), paid
 * from the turn of the slot's own app.  The last answers with the cost of what
 * follows, a step of the argument's decode or the process's first step.
 */
[[gnu::noinline]] static smlm_sched_answer_t
clear_stack(run_t *run, smlm_sched_worker_t worker, smlm_fuel_t quantum)
{
	const smlm_peers_t *peers = run->e->apps[worker.app].peers;
#ifndef SMLM_ENGINE_SEED_CLEARING_UNPOLLED
	const uint32_t most = quantum.raw < SMLM_ISA_POLL ? quantum.raw :
	    SMLM_ISA_POLL;
#else
	/* Seeded fault: one call clears the whole stack, with no poll between. */
	const uint32_t most = quantum.raw;
#endif
	uint32_t spent = 0, cost = SMLM_SCHED_CLEARING_STEP;
	bool more = true;

	while (more && most - spent >= SMLM_SCHED_CLEARING_STEP) {
		more = smlm_peers_clear(peers, worker.index);
		count_spent(run, SMLM_SCHED_CLEARING_STEP);
		spent += SMLM_SCHED_CLEARING_STEP;
	}
	if (!more)
		cost = cost_to_go_on(run, &peers->slots[worker.index]);
	return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_OUT_OF_FUEL,
	    .spent = smlm_fuel(spent), .cost = smlm_fuel(cost) });
}

/*
 * The call of a slot whose process a program spawned and whose stack is clear:
 * the steps that decode its argument, run and paid as clear_stack()'s units are.
 * One whose heap has no room for the argument ends here by that fault, before
 * its first instruction.
 */
[[gnu::noinline]] static smlm_sched_answer_t
take_argument(run_t *run, smlm_sched_worker_t worker, smlm_fuel_t quantum)
{
	const smlm_peers_t *peers = run->e->apps[worker.app].peers;
	smlm_process_slot_t *slot = &peers->slots[worker.index];
	const uint32_t most = quantum.raw < SMLM_ISA_POLL ? quantum.raw :
	    SMLM_ISA_POLL;
	uint32_t spent = 0;

	while (slot->starting == SMLM_STARTING_ARGUMENT &&
	    most - spent >= SMLM_ISA_ARGUMENT_STEP) {
		spent += SMLM_ISA_ARGUMENT_STEP;
		count_spent(run, SMLM_ISA_ARGUMENT_STEP);
		switch (smlm_peers_take_argument(peers, worker.index)) {
		case SMLM_RECEIPT_TAKEN:
		case SMLM_RECEIPT_GOES_ON:
			break;
		case SMLM_RECEIPT_NO_ROOM:
			end_process(run->e, worker.app, worker.index,
			    smlm_process_fault(slot->process,
			    SMLM_ISA_FAULT_HEAP_LIMIT,
			    smlm_fuel(quantum.raw - spent)));
			return ((smlm_sched_answer_t){
			    .kind = SMLM_SCHED_ENDED,
			    .spent = smlm_fuel(spent) });
		/* Not reached: the spawn packed the record. */
		case SMLM_RECEIPT_BAD_MESSAGE:
		case SMLM_RECEIPT_BUILD_OPEN:
		case SMLM_RECEIPT_WAITING:
		case SMLM_RECEIPT_REMOVED:
		case SMLM_RECEIPT_TIMED_OUT:
			__builtin_trap();
		}
	}
	return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_OUT_OF_FUEL,
	    .spent = smlm_fuel(spent),
	    .cost = smlm_fuel(cost_to_go_on(run, slot)) });
}

/*
 * The call of a slot whose process has ended: the units of its cleanup, while
 * they fit, within one window as in serve_source().  They are paid as the steps
 * of a process are, from the turn of the slot's own app.  It is out of line, so
 * that the call of a live process does not pay for it.
 */
[[gnu::noinline]] static smlm_sched_answer_t
clean(run_t *run, smlm_sched_worker_t worker, smlm_fuel_t quantum)
{
	const smlm_app_slot_t *app = &run->e->apps[worker.app];
#ifndef SMLM_ENGINE_SEED_CLEANUP_UNPOLLED
	const uint32_t most = quantum.raw < SMLM_ISA_POLL ? quantum.raw :
	    SMLM_ISA_POLL;
#else
	/* Seeded fault: one call does every unit, with no poll between. */
	const uint32_t most = quantum.raw;
#endif
	uint32_t spent = 0;
	bool more = true;

	while (more) {
		if (most - spent < SMLM_ENGINE_CLEANUP_STEP)
			return ((smlm_sched_answer_t){
			    .kind = SMLM_SCHED_OUT_OF_FUEL,
			    .spent = smlm_fuel(spent),
			    .cost = smlm_fuel(SMLM_ENGINE_CLEANUP_STEP) });
		more = smlm_peers_clean(app->peers, worker.index, app->code);
#ifdef SMLM_ENGINE_SEED_CLEANUP_UNPAID
		/* Seeded fault: the engine's books pay for all units but one. */
		while (more)
			more = smlm_peers_clean(app->peers, worker.index,
			    app->code);
#endif
#ifdef SMLM_ENGINE_SEED_CLEANUP_OTHER_APP
		/* Seeded fault: the first app of the engine pays for it. */
		run->e->sched.apps->deficit -= SMLM_ENGINE_CLEANUP_STEP;
		run->e->sched.apps[worker.app].deficit += SMLM_ENGINE_CLEANUP_STEP;
#endif
		count_spent(run, SMLM_ENGINE_CLEANUP_STEP);
		spent += SMLM_ENGINE_CLEANUP_STEP;
	}
	if (app->peers->halted)
		leave_empty(run->e, worker.app, worker.index);
	return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_WAITING,
	    .spent = smlm_fuel(spent) });
}

/*
 * The worker call: the mandatory queue, a source of the engine's own, or the
 * interpreter on the slot's process, on all the fuel that the worker may spend.
 *
 * Its answer is checked against what the scheduler trusts and does not check
 * (scheduler.h), so that a break of that contract stops the engine instead of
 * overdrawing the books.  The only other workers ever ready are the process
 * slots that smlm_start(), a send or a due time woke, and a slot stops being
 * ready when its process waits or ends.
 *
 * An end answers ENDED: the slot keeps the turn, for the cleanup that it owes
 * from then on.  A slot without a process is ready only while its cleanup
 * lasts.  A call that its own poll stopped is recorded as the engine's poll
 * records a stop, and the flag is not read again.
 */
static smlm_sched_answer_t
call(void *ctx, smlm_sched_worker_t worker, smlm_fuel_t quantum)
{
	run_t *run = ctx;
	smlm_engine_t *e = run->e;
	smlm_stop_reader_t stop = stop_reader(&e->poll_point);
	smlm_process_slot_t *slot;
	smlm_process_t *process;
	smlm_call_t c;
	uint32_t spent;

	if (worker.kind == SMLM_SCHED_MANDATORY) {
		if (quantum.raw != 0)
			arm(run);
		return (do_mandatory(run, quantum));
	}
	if (worker.kind == SMLM_SCHED_SOURCE &&
	    worker.index >= timer_source(e)) {
		if (quantum.raw != 0)
			arm(run);
		return (serve_source(run, worker.index, quantum));
	}
	if (worker.kind != SMLM_SCHED_SLOT ||
	    worker.index >= smlm_engine_processes(e, worker.app))
		__builtin_trap();
	slot = &e->apps[worker.app].peers->slots[worker.index];
	/* The mandatory queue has ended every process of an app that halted. */
	if (smlm_peer_live(e->apps[worker.app].peers, worker.index) == NULL) {
		if (quantum.raw != 0)
			arm(run);
		return (clean(run, worker, quantum));
	}
	process = slot->process;
	if (slot->starting != 0) [[clang::unlikely]] {
		if (slot->starting > SMLM_STARTING_CLEARED) {
			if (quantum.raw != 0)
				arm(run);
			return (slot->starting > SMLM_STARTING_ARGUMENT ?
			    clear_stack(run, worker, quantum) :
			    take_argument(run, worker, quantum));
		}
		/* A call with fuel commits a step: the process's life begins. */
		if (quantum.raw != 0) {
			slot->starting = 0;
			if (slot->restarts != NULL)
				slot->restarts->since = e->clock;
		}
	}
#ifndef SMLM_ENGINE_SEED_ARM_LATE
	if (quantum.raw != 0)
		arm(run);
#endif
#ifdef SMLM_ENGINE_SEED_OTHER_STATE
	/*
	 * Seeded fault: the app's second process goes on, at its first turn,
	 * on the first one's whole state, its pending operation included.  The
	 * unused end marks that the copy is made.
	 */
	if (worker.index == 1 && slot->end.left.raw == 0 &&
	    e->apps[worker.app].peers->slots->process != NULL) {
		slot->end.left = smlm_fuel(1);
		__builtin_memcpy(process,
		    e->apps[worker.app].peers->slots->process,
		    sizeof(smlm_process_storage_t));
	}
#endif
	/* A call that asks a cost commits nothing, so its turn goes on. */
	if (quantum.raw != 0 && smlm_sched_may_go_on(&e->sched))
		stop.turns = &run->turns;
	run->quantum = quantum;
	c = smlm_interpret(process, quantum, &stop);
	quantum = run->quantum;
#ifdef SMLM_ENGINE_SEED_ARM_LATE
	/* Seeded fault: the alarm is armed once the first call has returned. */
	if (quantum.raw != 0)
		arm(run);
#endif
	if (c.left.raw > quantum.raw)
		__builtin_trap();
	spent = quantum.raw - c.left.raw;
	count_spent(run, spent);
	switch (c.result) {
	case SMLM_ISA_RESULT_OUT_OF_FUEL:
		require_out_of_fuel(quantum, smlm_fuel(spent), c.needed);
		return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_OUT_OF_FUEL,
		    .spent = smlm_fuel(spent), .cost = c.needed });
	case SMLM_ISA_RESULT_YIELDED:
		if (spent == 0)
			__builtin_trap();
		return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_YIELDED,
		    .spent = smlm_fuel(spent) });
	case SMLM_ISA_RESULT_WAITING:
		if (spent == 0)
			__builtin_trap();
		return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_WAITING,
		    .spent = smlm_fuel(spent) });
	case SMLM_ISA_RESULT_STOPPED:
		if (spent == 0)
			__builtin_trap();
#ifdef SMLM_ENGINE_SEED_LOAD_AGAIN
		/* Seeded fault: the flag is read again, unseen by the port. */
		{
			smlm_stop_reader_t again = stop;

			again.observer = NULL;
			(void)smlm_stop_poll(&again, smlm_fuel(0));
		}
#endif
		stop_found(run);
		return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_STOPPED,
		    .spent = smlm_fuel(spent) });
	case SMLM_ISA_RESULT_HALTED:
	case SMLM_ISA_RESULT_RETURNED:
	case SMLM_ISA_RESULT_FAULTED:
		if (spent == 0)
			__builtin_trap();
		end_process(e, worker.app, worker.index, c);
		return ((smlm_sched_answer_t){ .kind = SMLM_SCHED_ENDED,
		    .spent = smlm_fuel(spent) });
	}
	__builtin_trap();
}

/*
 * A decision of the scheduler, as its trace record.  A turn's owner is its app
 * and its worker the process slot within the app; those of a service turn are
 * the count of app slots, which no app has, and the source.  The scheduler's
 * codes of a cause and a verdict become spec/trace's.  A run whose trace has
 * no reader at its start is not told any (smlm_run()).
 */
static void
decided(void *ctx, const smlm_sched_decision_t *d)
{
	smlm_engine_t *e = ((run_t *)ctx)->e;
	uint32_t code = 0;

	switch (d->kind) {
	case SMLM_SCHED_DECIDED_ROUND:
		SMLM_TRACE_WRITE(&e->trace, round, e->fuel,
		    &(smlm_trace_round_fields_t){ .first = d->first });
		return;
	case SMLM_SCHED_DECIDED_DISPATCH:
		SMLM_TRACE_WRITE(&e->trace, dispatch, e->fuel,
		    &(smlm_trace_dispatch_fields_t){
		    .owner = d->worker.kind == SMLM_SCHED_SOURCE ?
		    e->config.apps : d->worker.app,
		    .worker = d->worker.index, .credit = d->credit });
		return;
	case SMLM_SCHED_DECIDED_PASS:
		SMLM_TRACE_WRITE(&e->trace, pass, e->fuel,
		    &(smlm_trace_pass_fields_t){ .worker = d->worker.index });
		return;
	case SMLM_SCHED_DECIDED_TURN_END:
		switch (d->cause) {
		case SMLM_SCHED_CAUSE_CREDIT:
			code = SMLM_TRACE_TURN_END_CAUSE_CREDIT;
			break;
		case SMLM_SCHED_CAUSE_YIELD:
			code = SMLM_TRACE_TURN_END_CAUSE_YIELD;
			break;
		case SMLM_SCHED_CAUSE_NO_WORKER:
			code = SMLM_TRACE_TURN_END_CAUSE_NO_WORKER;
			break;
		}
		SMLM_TRACE_WRITE(&e->trace, turn_end, e->fuel,
		    &(smlm_trace_turn_end_fields_t){ .cause = code,
		    .credit = d->credit });
		return;
	case SMLM_SCHED_DECIDED_VERDICT:
#ifdef SMLM_ENGINE_SEED_NO_VERDICT
		/* Seeded fault: a kind of decision never reaches the trace. */
		return;
#endif
		switch (d->verdict) {
		case SMLM_SCHED_VERDICT_RETIRED:
			code = SMLM_TRACE_VERDICT_VERDICT_RETIRED;
			break;
		case SMLM_SCHED_VERDICT_ASLEEP:
			code = SMLM_TRACE_VERDICT_VERDICT_ASLEEP;
			break;
		case SMLM_SCHED_VERDICT_NO_READY:
			code = SMLM_TRACE_VERDICT_VERDICT_NO_READY_PROCESS;
			break;
		}
		SMLM_TRACE_WRITE(&e->trace, verdict, e->fuel,
		    &(smlm_trace_verdict_fields_t){ .app = d->worker.app,
		    .verdict = code });
		return;
	}
	__builtin_trap();
}

/*
 * The wake time of an engine whose time has not ended: 0 while it is runnable,
 * else the first due time.  Where that has come or a watch is owed a delivery,
 * and still nothing is runnable,
 * the service allowance cannot pay a tranche, and the wake time is the next
 * period's start.
 */
static uint64_t
wake_time(const smlm_engine_t *e, bool runnable)
{
	uint64_t at = smlm_timers_earliest(&e->timers);

	if (runnable)
		return (0);
#ifndef SMLM_ENGINE_SEED_OWED_WAKES_NOBODY
	/* Seeded fault: without this, the host sleeps on an owed delivery. */
	if (e->watches.count != 0)
		at = e->clock;
#endif
	if (at <= e->clock)
		at = e->period.end < SMLM_CLOCK_END ? e->period.end :
		    SMLM_CLOCK_END;
#ifdef SMLM_ENGINE_SEED_WAKE_LATE
	/* Seeded fault: the host is told to return one tick late. */
	return (at + (at < SMLM_CLOCK_END));
#else
	return (at);
#endif
}

/*
 * The engine loop, which is the scheduler's (scheduler.h), over the engine as
 * its environment.  Once the engine's time has ended a run does nothing else.
 * Every return disarms the alarm if the run armed it and consumes the stop
 * flag, whatever the reason.  The trace holds the call and what it returned
 * around the run's intakes and decisions; a run after the end of the engine's
 * time makes no entry observation (tracker trace_run_after_end).
 */
smlm_result_t
smlm_run(smlm_engine_t *e, uint32_t fuel, uint64_t deadline)
{
	run_t run = { .e = e, .deadline = deadline,
	    .turns = { .next = next_turn, .ctx = &run },
	    .alarm_owed = deadline != SMLM_NEVER };
	const smlm_sched_env_t env = { .ctx = &run, .call = call,
	    .observe = observe, .poll = poll, .mandatory = mandatory,
#ifdef SMLM_ENGINE_SEED_REPORT_UNREAD
	    /* Seeded fault: decisions are reported to an unread trace. */
	    .decided = decided };
#else
	    .decided = smlm_trace_has_reader(&e->trace) ? decided : NULL };
#endif
	smlm_result_t result = { .wake = SMLM_NEVER };
	smlm_sched_result_t r;

#ifdef SMLM_ENGINE_SEED_RESETS_DROPPED
	/* Seeded fault: what a return left owed is forgotten. */
	e->mandatory.first = NULL;
#endif
	e->poll_point.spent = 0;
	SMLM_TRACE_WRITE(&e->trace, run, e->fuel, &(smlm_trace_run_fields_t){
	    .fuel = fuel, .deadline = deadline });
	if (e->clock == SMLM_CLOCK_END) {
		result.reason = SMLM_RUN_ENDED;
	} else {
		r = smlm_sched_run(&e->sched, &env, smlm_fuel(fuel));
		result.spent = r.spent.raw;
		switch (r.reason) {
		case SMLM_SCHED_RETURN_STOP:
			result.reason = run.reason;
			break;
		case SMLM_SCHED_RETURN_IDLE:
			result.reason = SMLM_RUN_IDLE;
			break;
		case SMLM_SCHED_RETURN_GRANT:
			result.reason = SMLM_RUN_GRANT;
			result.needed = r.needed.raw;
			break;
		}
		if (result.reason != SMLM_RUN_ENDED)
			result.wake = wake_time(e, smlm_sched_runnable(
			    &e->sched, env.mandatory(env.ctx)));
	}
	if (deadline != SMLM_NEVER && !run.alarm_owed)
		e->port.alarm(e->port.ctx, SMLM_NEVER);
	atomic_exchange_explicit(&e->poll_point.stop_flag, 0,
	    memory_order_relaxed);
	SMLM_TRACE_WRITE(&e->trace, return, e->fuel, &result);
	return (result);
}

void
smlm_request_stop(smlm_engine_t *e)
{
	atomic_store_explicit(&e->poll_point.stop_flag, 1, memory_order_relaxed);
}

smlm_ring_t *
smlm_engine_ring(smlm_engine_t *e, uint32_t queue)
{
	if (queue >= e->config.queues)
		return (NULL);
	return ((smlm_ring_t *)(void *)(e->rings + (size_t)queue *
	    e->ring_bytes));
}

/*
 * From an interrupt handler.  It reads only the configuration and the
 * place of the rings, which smlm_init() wrote before any producer could
 * run and which never change, and the ring of queue.
 */
bool
smlm_post_isr(smlm_engine_t *e, uint32_t queue, const smlm_event_t *event)
{
	smlm_ring_t *ring = smlm_engine_ring(e, queue);

	if (ring == NULL)
		return (false);
	return (smlm_ring_post(ring, e->config.queue_records, event));
}
