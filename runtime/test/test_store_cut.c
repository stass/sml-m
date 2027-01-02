/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store in C through every order of events that spec/tla/Store.tla has, up to a
 * bound: programs that start and set values, each operation that completes, is refused or
 * is cut, a start whose read is refused, and the command that clears everything.  The
 * memory is Memory.tla's, of real bits (range_memory.h).
 *
 * The board here is the C code; what stands beside it in world_t is the model's history,
 * and the actions and the properties have the model's names.  The store's next operation
 * begins at once, at the time that it waits for.  The power may go before it all the same:
 * for an erase that is the power going before the value was set, and for a write it is a
 * case of PowerLost.  The values are numbered as they are set, so that no two are alike.
 *
 * A start is tried behind every save and every cut, over each reading of the range, and
 * what it would hand out is held against the history.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "range_memory.h"
#include "smlmicro.h"
#include "store_bytes.h"
#include "store_range.h"
#include "unit.h"

/*
 * Keys that differ in one byte alone.  A slot takes one long value with one short one
 * behind it, or three short ones.
 */
#define	BEST	UINT64_C(0x0100000000000007)
#define	COLOR	UINT64_C(0x0200000000000007)
#define	TRIM	UINT64_C(0x0100000000000008)

enum {
	SHORT = 70, LONG = 150, NUMBER = SMLM_STORE_NUMBER_BYTES,
	LINES = 2,		/* the most of a program */
	SAVES = 12,		/* the most saves that a script can leave unended */
	TRAIL = 96,		/* the most events of a script */
	/* The sanitizers slow the long scripts down, and the other build has them. */
#ifndef SMLM_SANITIZED
	CUT_STARTS = 4, STEPS = 5,
#else
	CUT_STARTS = 3, STEPS = 4,
#endif
	HZ = 1000, PACE_MS = SMLM_STORE_RP2040_PACE_MS,
	NONE = UINT32_MAX,
};

/* A line of a program's: a value, and the lengths of it that a script sets. */
typedef struct line {
	uint64_t		key;
	smlm_store_value_kind_t	kind;
	uint32_t		lengths[2];	/* the longest first; 0: no other */
} line_t;

typedef struct program {
	const char	*name;
	uint32_t	 lines;
	line_t		 line[LINES];
} program_t;

static const program_t programs[] = {
	{ "game", 1, { { BEST, SMLM_STORE_VALUE_KIND_BYTES, { LONG, SHORT } } } },
	{ "lamp", 1, { { COLOR, SMLM_STORE_VALUE_KIND_BYTES, { LONG, SHORT } } } },
	{ "edit", 1, { { COLOR, SMLM_STORE_VALUE_KIND_BYTES, { SHORT, 0 } } } },
	{ "twin", 2, { { COLOR, SMLM_STORE_VALUE_KIND_NUMBER, { NUMBER, 0 } },
	    { TRIM, SMLM_STORE_VALUE_KIND_BYTES, { SHORT, 0 } } } },
};

enum { GAME = 1, LAMP = 2, EDIT = 4, TWIN = 8 };	/* bits of a bound's programs */
enum { PROGRAMS = sizeof(programs) / sizeof(programs[0]) };

/* What a family of scripts has, and how often. */
typedef struct bound {
	uint32_t	programs;
	uint32_t	starts;
	uint32_t	sets;		/* in one start */
	uint32_t	more_sets;	/* in a script, while an operation is out */
	uint32_t	refusals;
	uint32_t	cuts;		/* of an operation; power goes between two without a bound */
	uint32_t	clears;
	bool		short_only;
} bound_t;

/* An entry as the history has it: the value is the number that all its bytes are. */
typedef struct entry {
	uint64_t	key;
	uint32_t	kind;
	uint32_t	length;
	uint32_t	value;
} entry_t;

typedef struct entries {
	entry_t		at[8];
	uint32_t	count;
} entries_t;

typedef struct saves {
	entries_t	at[SAVES];
	uint32_t	count;
} saves_t;

typedef struct event {
	const char	*name;
	uint32_t	 n;
} event_t;

typedef struct world {
	range_memory_t		 memory;
	/* The board: RAM, which is gone with the power. */
	const program_t		*run;
	smlm_store_t		 store;
	smlm_store_value_t	 values[LINES];
	uint8_t			 bytes[LINES][LONG];
	smlm_range_op_t		 op;
	uint64_t		 now;		/* goes on to what the store waits for */
	/* The history. */
	entries_t		 ended, seen;
	saves_t			 unended, doubt;
	uint32_t		 paid;		/* writes since this start's last erase */
	bool			 changed;	/* a value was set since the last save began */
	bool			 unread;
	bool			 cleared;
	bool			 unwatched;	/* the properties are not looked at */
	/* What is left of the bound, and how the script came here. */
	bound_t			 left;
	uint32_t		 sets_left;	/* in this start */
	uint32_t		 set;		/* the number of the value last set */
	event_t			 trail[TRAIL];
	uint32_t		 events;
} world_t;

/* The script under way, one at a time, and the test that it is of. */
static world_t world;
static smlm_unit_t *test;
static uint64_t scripts;

static void
holds(const char *property, bool it_holds)
{
	if (it_holds || world.unwatched || smlm_unit_failed(test))
		return;
	smlm_unit_fail(test, __FILE__, __LINE__, property);
	for (uint32_t i = 0; i < world.events; i++)
		fprintf(stderr, "  %s %u\n", world.trail[i].name,
		    world.trail[i].n);
}

/* ---- entries ---- */

static bool
equal_entry(const entry_t *a, const entry_t *b)
{
	return (a->key == b->key && a->kind == b->kind &&
	    a->length == b->length && a->value == b->value);
}

static bool
equal(const entries_t *a, const entries_t *b)
{
	if (a->count != b->count)
		return (false);
	for (uint32_t i = 0; i < a->count; i++)
		if (!equal_entry(&a->at[i], &b->at[i]))
			return (false);
	return (true);
}

static bool
is_among(const entries_t *entries, const saves_t *saves)
{
	for (uint32_t i = 0; i < saves->count; i++)
		if (equal(entries, &saves->at[i]))
			return (true);
	return (false);
}

/* The number that all bytes of a value are, or NONE where they differ. */
static uint32_t
number_of(const uint8_t *bytes, uint32_t length)
{
	for (uint32_t i = 1; i < length; i++)
		if (bytes[i] != bytes[0])
			return (NONE);
	return (bytes[0]);
}

static entries_t
entries_of(const store_content_t *content)
{
	entries_t entries = { .count = content->count };

	for (uint32_t i = 0; i < content->count; i++)
		entries.at[i] = (entry_t){
			.key = content->entries[i].key,
			.kind = content->entries[i].kind,
			.length = content->entries[i].length,
			.value = number_of(content->entries[i].value,
			    content->entries[i].length),
		};
	return (entries);
}

static entries_t
entries_in(const smlm_store_slot_t *slot)
{
	store_content_t content = { .count = 0 };

	if (slot != NULL && !store_bytes_read(slot, &content))
		holds("a snapshot in RAM is whole", false);
	return (entries_of(&content));
}

static uint32_t
bytes_of(const entries_t *entries)
{
	uint32_t bytes = 0;

	for (uint32_t i = 0; i < entries->count; i++)
		bytes += SMLM_STORE_ENTRY_SIZE + entries->at[i].length;
	return (bytes);
}

static bool
holds_entry(const entries_t *entries, const entry_t *entry)
{
	for (uint32_t i = 0; i < entries->count; i++)
		if (equal_entry(&entries->at[i], entry))
			return (true);
	return (false);
}

static const entry_t *
find(const entries_t *entries, uint64_t key)
{
	for (uint32_t i = 0; i < entries->count; i++)
		if (entries->at[i].key == key)
			return (&entries->at[i]);
	return (NULL);
}

/* The program's kept values, as they now stand in RAM. */
static entries_t
kept(void)
{
	entries_t entries = { .count = 0 };

	for (uint32_t i = 0; i < world.run->lines; i++)
		if (world.values[i].kept)
			entries.at[entries.count++] = (entry_t){
				.key = world.run->line[i].key,
				.kind = world.run->line[i].kind,
				.length = world.values[i].length,
				.value = number_of(world.values[i].bytes,
				    world.values[i].length),
			};
	return (entries);
}

/* ---- the readings of the range ---- */

/* The cell of the newest snapshot: by turn, then by place; NONE without one. */
static uint32_t
newest(const smlm_store_slot_t *const cells[static RANGE_CELLS])
{
	store_content_t content;
	uint32_t best = NONE;
	uint32_t turn = 0;

	for (uint32_t c = 0; c < RANGE_CELLS; c++)
		if (store_bytes_read(cells[c], &content) &&
		    (best == NONE || content.turn >= turn)) {
			best = c;
			turn = content.turn;
		}
	return (best);
}

/*
 * A start of the program in store, which reads cells but for the one that is refused, or
 * NONE: the values have first values of no bytes.
 */
static void
start_store(smlm_store_t *store, const program_t *program,
    smlm_store_value_t values[static LINES], uint8_t bytes[static LINES][LONG],
    const smlm_store_slot_t *const cells[static RANGE_CELLS], uint32_t refused)
{
	smlm_range_op_t op;

	for (uint32_t i = 0; i < program->lines; i++)
		values[i] = (smlm_store_value_t){
			.key = program->line[i].key,
			.bytes = bytes[i],
			.kind = program->line[i].kind,
			.most = (uint8_t)program->line[i].lengths[0],
		};
	smlm_store_begin(store, values, program->lines, HZ, PACE_MS);
	while (store->state == SMLM_STORE_READING) {
		op = smlm_store_next(store, 0);
		if (op.work != SMLM_RANGE_READ) {
			holds("a start reads", false);
			return;
		}
		if (range_cell_of(&op) != refused)
			memcpy(op.to, cells[range_cell_of(&op)],
			    sizeof(smlm_store_slot_t));
		smlm_store_ended(store, range_cell_of(&op) != refused);
	}
}

/* ---- the properties ---- */

/*
 * What a start would read, were it to come now: one newest snapshot whatever the bytes,
 * of a save that ended last or was cut or failed behind it, and of what the last start
 * read or later.
 */
static void
would_read(void)
{
	static smlm_store_t store;
	static smlm_store_value_t values[LINES];
	static uint8_t bytes[LINES][LONG];
	const smlm_store_slot_t *cells[RANGE_CELLS];
	entries_t read;
	uint32_t c;

	for (uint32_t n = 0; range_memory_reading(&world.memory, n, cells); n++) {
		start_store(&store, &programs[0], values, bytes, cells, NONE);
		read = entries_in(store.sequence.slot);
		c = newest(cells);
		holds("OneAnswer", (store.sequence.slot == NULL) == (c == NONE) &&
		    (c == NONE || (store.unit == c / SMLM_STORE_SLOTS &&
		    memcmp(store.sequence.slot, cells[c],
		    sizeof(*cells[c])) == 0)));
		if (!world.cleared)
			continue;
		holds("OldOrNew", equal(&read, &world.ended) ||
		    is_among(&read, &world.unended));
		holds("LaterSaveStands", equal(&read, &world.seen) ||
		    is_among(&read, &world.doubt));
	}
}

/*
 * A save holds the program's kept values, and behind them what was kept before, in its
 * order, without the keys that were set and up to the first that has no room.
 */
static void
others_stay(void)
{
	const entries_t saved = entries_in(
	    (const smlm_store_slot_t *)world.op.from);
	const entries_t front = kept();
	entries_t due = front;
	bool has_room = true;

	for (uint32_t i = 0; has_room && i < world.seen.count; i++) {
		if (find(&front, world.seen.at[i].key) != NULL)
			continue;
		has_room = bytes_of(&due) + SMLM_STORE_ENTRY_SIZE +
		    world.seen.at[i].length <= SMLM_STORE_ENTRIES_BYTES;
		if (has_room)
			due.at[due.count++] = world.seen.at[i];
	}
	holds("OthersStay", equal(&saved, &due));
}

static void
head_stays(void)
{
	const smlm_store_slot_t *cells[RANGE_CELLS];
	uint32_t c;

	for (uint32_t n = 0; range_memory_reading(&world.memory, n, cells); n++) {
		c = newest(cells);
		holds("HeadStays", c == NONE ||
		    c / SMLM_STORE_SLOTS != world.op.unit);
	}
}

static void
turns_rise(void)
{
	store_content_t content;
	uint32_t turn;

	store_bytes_read((const smlm_store_slot_t *)world.op.from, &content);
	turn = content.turn;
	for (uint32_t c = 0; c < RANGE_CELLS; c++)
		for (uint32_t i = 0; i < world.memory.cells[c].readings; i++)
			if (store_bytes_read(&world.memory.cells[c].range[i],
			    &content))
				holds("TurnsRise", content.turn < turn);
}

/*
 * A program is handed what was kept: entries of its values' keys and kinds alone, and for
 * each value the first of its key, unless the line does not admit it.
 */
static void
is_handed(void)
{
	const entry_t *entry;
	entries_t has = kept();
	entries_t due = { .count = 0 };

	for (uint32_t i = 0; i < has.count; i++)
		holds("NoForeign", holds_entry(&world.seen, &has.at[i]));
	for (uint32_t i = 0; i < world.run->lines; i++) {
		entry = find(&world.seen, world.run->line[i].key);
		if (entry != NULL && entry->kind == world.run->line[i].kind &&
		    entry->length <= world.run->line[i].lengths[0])
			due.at[due.count++] = *entry;
	}
	holds("KeptIsHanded", equal(&has, &due));
}

/* ---- the board ---- */

static void
save_is(saves_t *saves, const entries_t *entries)
{
	if (is_among(entries, saves))
		return;
	if (saves->count == SAVES)
		abort();
	saves->at[saves->count++] = *entries;
}

/* BeginErase and BeginWrite: what the store names next, if nothing is out. */
static void
begins(void)
{
	const uint64_t wake = smlm_store_wake(&world.store);

	if (wake == SMLM_NEVER)
		return;
	if (wake > world.now)
		world.now = wake;
	world.op = smlm_store_next(&world.store, world.now);
	if (world.op.work == SMLM_RANGE_NOTHING)
		return;

	holds("UnreadIsFirst", !world.unread);
	holds("OnlySetsWrite", world.changed);
	holds("an operation is in the range",
	    world.op.work != SMLM_RANGE_READ &&
	    world.op.unit < SMLM_STORE_UNITS && world.op.slot < SMLM_STORE_SLOTS);
	if (smlm_unit_failed(test))
		return;
	if (world.op.work == SMLM_RANGE_ERASE) {
		holds("EraseEarned", world.paid >= SMLM_STORE_SLOTS);
		if (world.cleared)
			head_stays();
		return;
	}
	holds("WrittenOnce", world.memory.cells[range_cell_of(&world.op)].clean);
	if (world.cleared)
		turns_rise();
	others_stay();
	world.changed = false;
	world.paid++;
}

/* ---- the actions ---- */

/*
 * Each does what one of its cases, n, says, or gives false when there are fewer; nothing
 * has changed then, or the caller undoes it.
 */
typedef bool	(action_t)(uint32_t n);

static const program_t *
program_of(uint32_t n)
{
	for (uint32_t i = 0; i < PROGRAMS; i++)
		if ((world.left.programs >> i) % 2 != 0 && n-- == 0)
			return (&programs[i]);
	return (NULL);
}

static uint32_t
program_count(void)
{
	return ((uint32_t)__builtin_popcount(world.left.programs));
}

static void
starts(const program_t *program,
    const smlm_store_slot_t *const cells[static RANGE_CELLS], uint32_t refused)
{
	world.left.starts--;
	world.sets_left = world.left.sets;
	world.run = program;
	world.now = 0;
	world.op = (smlm_range_op_t){ .work = SMLM_RANGE_NOTHING };
	world.paid = SMLM_STORE_SLOTS;
	world.changed = false;
	world.unread = refused != NONE;
	start_store(&world.store, program, world.values, world.bytes, cells,
	    refused);
}

static bool
start(uint32_t n)
{
	const smlm_store_slot_t *cells[RANGE_CELLS];

	if (world.run != NULL || world.left.starts == 0 ||
	    !range_memory_reading(&world.memory, n / program_count(), cells))
		return (false);
	starts(program_of(n % program_count()), cells, NONE);
	world.seen = entries_in(world.store.sequence.slot);
	world.doubt.count = 0;
	is_handed();
	begins();
	return (true);
}

/* The read of one cell is refused. */
static bool
start_unread(uint32_t n)
{
	const uint32_t refused = n / program_count() % RANGE_CELLS;
	const smlm_store_slot_t *cells[RANGE_CELLS];

	if (world.run != NULL || world.left.starts == 0 ||
	    world.left.refusals == 0 || !range_memory_reading(&world.memory,
	    n / program_count() / RANGE_CELLS, cells))
		return (false);
	world.left.refusals--;
	starts(program_of(n % program_count()), cells, refused);
	holds("UnreadIsFirst", kept().count == 0);
	begins();
	return (true);
}

/* The n-th way to set a value of the program that runs: a line and a length. */
static bool
choose_set(uint32_t n, uint32_t *line, uint32_t *length)
{
	for (uint32_t i = 0; i < world.run->lines; i++)
		for (uint32_t k = 0; k < 2; k++) {
			*length = world.run->line[i].lengths[k];
			if (*length == 0 || (world.left.short_only &&
			    *length == LONG) || n-- != 0)
				continue;
			*line = i;
			return (true);
		}
	return (false);
}

static bool
set(uint32_t n)
{
	uint8_t bytes[LONG];
	uint32_t line, length;

	if (world.run == NULL || world.sets_left == 0 ||
	    !choose_set(n, &line, &length))
		return (false);
	if (world.op.work != SMLM_RANGE_NOTHING) {
		if (world.left.more_sets == 0)
			return (false);
		world.left.more_sets--;
	}
	world.sets_left--;
	world.set++;
	memset(bytes, (int)world.set, sizeof(bytes));
	holds("a value is set", smlm_store_change(&world.store, line, bytes,
	    length, world.now) == SMLM_STORE_SET_CHANGED);
	world.changed = true;
	begins();
	return (true);
}

/* EraseEnds and WriteEnds. */
static bool
ends(uint32_t n)
{
	const smlm_range_work_t work = world.op.work;
	entries_t saved;

	if (work == SMLM_RANGE_NOTHING ||
	    !range_memory_completes(&world.memory, &world.op, n))
		return (false);

	if (work == SMLM_RANGE_ERASE) {
		world.paid = 0;
	} else {
		saved = entries_in((const smlm_store_slot_t *)world.op.from);
		world.seen = saved;
		world.doubt.count = 0;
		if (world.cleared) {
			world.ended = saved;
			world.unended.count = 0;
		}
	}
	world.op.work = SMLM_RANGE_NOTHING;
	smlm_store_ended(&world.store, true);
	if (work == SMLM_RANGE_WRITE) {
		saved = entries_in(world.store.sequence.slot);
		holds("StartChangesNothing", equal(&saved, &world.seen));
		would_read();
	}
	begins();
	return (true);
}

/* Forgets those of saves that no cell can give, since no start is to read them. */
static void
keep_readable(saves_t *saves)
{
	store_content_t content;
	entries_t entries;
	saves_t readable = { .count = 0 };

	for (uint32_t c = 0; c < RANGE_CELLS; c++)
		for (uint32_t i = 0; i < world.memory.cells[c].readings; i++) {
			if (!store_bytes_read(&world.memory.cells[c].range[i],
			    &content))
				continue;
			entries = entries_of(&content);
			if (is_among(&entries, saves))
				save_is(&readable, &entries);
		}
	*saves = readable;
}

/* The operation leaves of its target what one does that did not complete. */
static bool
breaks_off(uint32_t n)
{
	entries_t saved;

	if (!range_memory_breaks_off(&world.memory, &world.op, n))
		return (false);
	if (world.op.work == SMLM_RANGE_WRITE && world.cleared) {
		saved = entries_in((const smlm_store_slot_t *)world.op.from);
		save_is(&world.unended, &saved);
		save_is(&world.doubt, &saved);
		keep_readable(&world.unended);
		keep_readable(&world.doubt);
	}
	return (true);
}

static bool
fails(uint32_t n)
{
	if (world.op.work == SMLM_RANGE_NOTHING || world.left.refusals == 0 ||
	    !breaks_off(n))
		return (false);
	world.left.refusals--;
	if (world.op.work == SMLM_RANGE_ERASE)
		world.paid = 0;
	world.op.work = SMLM_RANGE_NOTHING;
	smlm_store_ended(&world.store, false);
	begins();
	return (true);
}

/* Case 0 is before the operation where that is a write, or where none is out. */
static bool
power_lost(uint32_t n)
{
	const bool is_between = n == 0 && world.op.work != SMLM_RANGE_ERASE;

	if (world.run == NULL)
		return (false);
	if (world.op.work == SMLM_RANGE_WRITE && !is_between)
		n--;
	if (world.op.work != SMLM_RANGE_NOTHING && !is_between) {
		if (world.left.cuts == 0 || !breaks_off(n))
			return (false);
		world.left.cuts--;
	} else if (!is_between) {
		return (false);
	}
	world.run = NULL;
	world.op.work = SMLM_RANGE_NOTHING;
	would_read();
	return (true);
}

static void
forget(bool all)
{
	world.left.clears--;
	world.ended.count = 0;
	world.unended.count = 0;
	world.seen.count = 0;
	world.doubt.count = 0;
	world.cleared = all;
}

static bool
clear(uint32_t n)
{
	if (world.run != NULL || world.left.clears == 0 || n != 0)
		return (false);
	range_memory_erase(&world.memory);
	forget(true);
	would_read();
	return (true);
}

/* Some units are erased, a bit of n for each, and the erase of one is cut. */
static bool
clear_cut(uint32_t n)
{
	smlm_range_op_t erase = { .work = SMLM_RANGE_ERASE };
	const uint32_t done = n / SMLM_STORE_UNITS;

	if (world.run != NULL || world.left.clears == 0 ||
	    done >> SMLM_STORE_UNITS != 0)
		return (false);
	for (erase.unit = 0; erase.unit < SMLM_STORE_UNITS; erase.unit++) {
		if (erase.unit == n % SMLM_STORE_UNITS)
			range_memory_breaks_off(&world.memory, &erase, 0);
		else if ((done >> erase.unit) % 2 != 0)
			range_memory_completes(&world.memory, &erase, 0);
	}
	forget(false);
	would_read();
	return (true);
}

static const struct {
	const char	*name;
	action_t	*take;
} actions[] = {
	{ "Start", start },
	{ "StartUnread", start_unread },
	{ "Set", set },
	{ "Ends", ends },
	{ "Fails", fails },
	{ "PowerLost", power_lost },
	{ "Clear", clear },
	{ "ClearCut", clear_cut },
};

/*
 * Every script that goes on from here.  The depth is that of a script's events, which the
 * bound holds below TRAIL.
 */
static void
go_on(void)
{
	world_t *before = malloc(sizeof(*before));
	bool is_end = true;

	if (before == NULL || world.events == TRAIL)
		abort();
	*before = world;
	for (uint32_t a = 0; a < sizeof(actions) / sizeof(actions[0]); a++)
		for (uint32_t n = 0; !smlm_unit_failed(test); n++) {
			world.trail[world.events++] = (event_t){
				.name = actions[a].name,
				.n = n,
			};
			if (!actions[a].take(n)) {
				world = *before;
				break;
			}
			is_end = false;
			if (!smlm_unit_failed(test))
				go_on();
			world = *before;
		}
	if (is_end)
		scripts++;
	free(before);
}

/* Every script of the bound over the memory as it stands. */
static void
run(const bound_t *bound)
{
	const smlm_store_slot_t *cells[RANGE_CELLS];
	uint32_t c;

	world.left = *bound;
	world.cleared = true;
	range_memory_reading(&world.memory, 0, cells);
	c = newest(cells);
	world.ended = entries_in(c == NONE ? NULL : cells[c]);
	world.seen = world.ended;
	would_read();
	go_on();
}

static void
run_from_erased(smlm_unit_t *unit, const bound_t *bound)
{
	test = unit;
	scripts = 0;
	memset(&world, 0, sizeof(world));
	range_memory_erase(&world.memory);
	run(bound);
	printf("  %llu scripts\n", (unsigned long long)scripts);
}

/* ---- the cases ---- */

/* Cuts and refusals in a row, and around the range. */
static void
test_cuts(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.programs = LAMP, .short_only = true,
		.starts = CUT_STARTS, .sets = 2, .more_sets = 1, .refusals = 1,
		.cuts = 3,
	});
}

/* A start that goes around the range twice, and the start behind it. */
static void
test_round(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.programs = EDIT,
		.starts = 2, .sets = 2 * RANGE_CELLS + 1, .cuts = 2,
	});
}

/* A program and its edit, whose line admits less than what may be kept of its key. */
static void
test_shorter_line(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.programs = LAMP | EDIT,
		.starts = 3, .sets = 2, .cuts = 1,
	});
}

/* Three programs, whose entries do not all have room. */
static void
test_room(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.programs = GAME | LAMP | TWIN,
		.starts = 3, .sets = 2,
	});
}

/* The command that clears, whole and cut. */
static void
test_clears(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.programs = LAMP, .short_only = true,
		.starts = 2, .sets = 2, .cuts = 1, .clears = 2,
	});
}

/* A snapshot that no save made; the second kind has a key twice. */
static smlm_store_slot_t
foreign(uint32_t turn, bool twice)
{
	uint8_t value[SHORT];
	smlm_store_slot_t slot;

	store_bytes_begin(&slot, turn);
	memset(value, 201, sizeof(value));
	if (twice)
		store_bytes_add(&slot, &(store_entry_t){ COLOR, value,
		    SMLM_STORE_VALUE_KIND_NUMBER, NUMBER });
	memset(value, 202, sizeof(value));
	store_bytes_add(&slot, &(store_entry_t){ COLOR, value,
	    SMLM_STORE_VALUE_KIND_BYTES, SHORT });
	return (slot);
}

/* A range that begins with two snapshots of any turns in any places, or one. */
static void
test_foreign(smlm_unit_t *unit)
{
	static const uint32_t turns[] = {
		0, 1, SMLM_STORE_GREATEST_TURN - 1, SMLM_STORE_GREATEST_TURN,
	};
	enum { KINDS = 2 * sizeof(turns) / sizeof(turns[0]) };
	smlm_store_slot_t slot;

	test = unit;
	scripts = 0;
	for (uint32_t i = 0; i < RANGE_CELLS * KINDS; i++)
		for (uint32_t j = i % RANGE_CELLS; j < RANGE_CELLS * KINDS; j++) {
			if (j % RANGE_CELLS < i % RANGE_CELLS ||
			    smlm_unit_failed(unit))
				continue;
			memset(&world, 0, sizeof(world));
			range_memory_erase(&world.memory);
			slot = foreign(turns[j / RANGE_CELLS / 2],
			    j / RANGE_CELLS % 2 != 0);
			range_memory_put(&world.memory, j % RANGE_CELLS, &slot);
			slot = foreign(turns[i / RANGE_CELLS / 2],
			    i / RANGE_CELLS % 2 != 0);
			range_memory_put(&world.memory, i % RANGE_CELLS, &slot);
			run(&(bound_t){ .programs = LAMP | TWIN,
			    .short_only = true, .starts = 2, .sets = 1, .cuts = 1 });
		}
	printf("  %llu scripts\n", (unsigned long long)scripts);
}

/*
 * Saves one value after another: way n of step i is a program, by n / 2, and one of the
 * two ways to set its values.  A program goes on where the step before was its own, or
 * starts anew at every step.  What each save leaves goes into after, for the caller to
 * compare, and nothing else is held against it.
 */
static void
save_in_turn(const uint32_t *ways, uint32_t count, bool starts_anew,
    entries_t *after)
{
	static const uint32_t order[] = { 0, 1, 3 };	/* game, lamp, twin */

	memset(&world, 0, sizeof(world));
	range_memory_erase(&world.memory);
	world.unwatched = true;
	world.left = (bound_t){ .starts = count, .sets = count };
	world.cleared = true;
	for (uint32_t i = 0; i < count; i++) {
		const program_t *program = &programs[order[ways[i] / 2]];

		if (world.run != NULL && (starts_anew || world.run != program))
			power_lost(0);
		if (world.run == NULL) {
			world.left.programs = 1u << order[ways[i] / 2];
			start(0);
		}
		set(ways[i] % 2);
		while (world.op.work != SMLM_RANGE_NOTHING &&
		    !smlm_unit_failed(test))
			ends(0);
		after[i] = world.seen;
	}
}

/* Every script of STEPS saves, as it is and with a start behind every save. */
static void
test_start_between_saves(smlm_unit_t *unit)
{
	enum { WAYS = 6 };
	entries_t as_it_is[STEPS], with_starts[STEPS];
	uint32_t ways[STEPS];
	uint32_t scripts_due = 1;

	test = unit;
	for (uint32_t i = 0; i < STEPS; i++)
		scripts_due *= WAYS;
	for (uint32_t script = 0; script < scripts_due; script++) {
		for (uint32_t i = 0, rest = script; i < STEPS; i++, rest /= WAYS)
			ways[i] = rest % WAYS;
		save_in_turn(ways, STEPS, false, as_it_is);
		save_in_turn(ways, STEPS, true, with_starts);
		for (uint32_t i = 0; i < STEPS; i++)
			SMLM_CHECK(unit, equal(&as_it_is[i], &with_starts[i]));
		if (smlm_unit_failed(unit))
			return;
	}
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_start_between_saves),
	SMLM_UNIT_CASE(test_cuts),
	SMLM_UNIT_CASE(test_round),
	SMLM_UNIT_CASE(test_shorter_line),
	SMLM_UNIT_CASE(test_room),
	SMLM_UNIT_CASE(test_clears),
	SMLM_UNIT_CASE(test_foreign),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
