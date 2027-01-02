/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The log of rows in C through every order of events that spec/tla/Rows.tla has, up to a
 * bound: programs that start and add rows, each operation that completes, is refused or is
 * cut, a start whose read of a unit is refused, and the command that clears the range, whole
 * and cut in each erase.  The memory is Memory.tla's, of real bits (range_memory.h).
 *
 * The writer and the reader are the C code; what stands beside them in world_t is the
 * model's history, and the actions and the properties have the model's names.  A row's
 * numbers are all its place in the order of adding, behind the rows that the range began
 * with, so what is fetched says by itself which row it is.  InOrder is looked at within each
 * table, as each has a file of its own.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kept_bytes.h"
#include "range_memory.h"
#include "rows_bytes.h"
#include "rows_log.h"
#include "smlmicro.h"
#include "unit.h"

enum {
	UNITS = RANGE_UNITS, PAGES = RANGE_SLOTS, CELLS = RANGE_CELLS,
	ROWS = 32,		/* the most of a script: those at first, and the added */
	TRAIL = 96,		/* the most events of a script */
	/* The sanitizers slow the long scripts down, and the other build has them. */
#ifndef SMLM_SANITIZED
	CUT_STARTS = 4, CUTS = 3, CLEAR_CUTS = 1, FULL_CUTS = 1,
	FOREIGN_STARTS = 2,
#else
	CUT_STARTS = 3, CUTS = 2, CLEAR_CUTS = 0, FULL_CUTS = 0,
	FOREIGN_STARTS = 1,
#endif
	HZ = 1000,
	NONE = UINT32_MAX,
};

static_assert(PAGES == SMLM_ROWS_PAGES && CELLS < ROWS);

/* ---- the tables ---- */

#define	NAME(name)	{ (const uint8_t *)(name), sizeof(name) - 1 }

/* Two of them have as many columns. */
static const smlm_rows_head_t tables[] = {
	{ .project = NAME("logger"), .table = NAME("climate"), .column_count = 2,
	    .columns = { NAME("warm"), NAME("wet") } },
	{ .project = NAME("logger"), .table = NAME("garden"), .column_count = 2,
	    .columns = { NAME("warm"), NAME("wet") } },
	{ .project = NAME("logger"), .table = NAME("motion"), .column_count = 3,
	    .columns = { NAME("x"), NAME("y"), NAME("z") } },
};

enum { CLIMATE = 1, GARDEN = 2, MOTION = 4 };	/* bits of a bound's tables */
enum { TABLES = sizeof(tables) / sizeof(tables[0]) };

/* What a family of scripts has, and how often. */
typedef struct bound {
	uint32_t	tables;
	uint32_t	starts;
	uint32_t	rows;		/* in a script */
	uint32_t	rows_of_start;	/* 0: as many as a script has */
	uint32_t	refusals;
	uint32_t	cuts;		/* of an operation; power goes between two without a bound */
	uint32_t	clears;
} bound_t;

typedef struct event {
	const char	*name;
	uint32_t	 n;
} event_t;

/* A set of rows, of units or of cells has a bit for each. */
typedef struct world {
	range_memory_t		 memory;
	/* The board: RAM, which is gone with the power. */
	const smlm_rows_head_t	*run;
	smlm_rows_log_t		 log;
	smlm_range_op_t		 op;
	uint64_t		 now;
	uint32_t		 open;		/* the rows that wait */
	/* The history. */
	uint32_t		 found;		/* units in which its pass met a whole page */
	uint32_t		 start;		/* this one, counted from 1; 0: at first */
	uint32_t		 rows;		/* their count, those at first too */
	uint32_t		 row_start[ROWS];
	uint32_t		 row_table[ROWS];	/* NONE: no head had it at first */
	uint32_t		 cell_start[CELLS];	/* which wrote last there */
	uint32_t		 cell_rows[CELLS];
	uint32_t		 written;
	uint32_t		 doubtful;	/* units */
	bool			 mixed;
	/* What is left of the bound, and how the script came here. */
	bound_t			 left;
	event_t			 trail[TRAIL];
	uint32_t		 rows_left;	/* in this start */
	uint32_t		 events;
} world_t;

/* The script under way, one at a time, and the test that it is of. */
static world_t world;
static smlm_unit_t *test;
static uint64_t scripts;

static void
holds(const char *property, bool it_holds)
{
	if (it_holds || smlm_unit_failed(test))
		return;
	smlm_unit_fail(test, __FILE__, __LINE__, property);
	for (uint32_t i = 0; i < world.events; i++)
		fprintf(stderr, "  %s %u\n", world.trail[i].name,
		    world.trail[i].n);
}

static bool
is_in(uint32_t set, uint32_t member)
{
	return ((set >> member) % 2 != 0);
}

/* ---- the properties ---- */

static bool
equal_name(const smlm_rows_name_t *a, const smlm_rows_name_t *b)
{
	return (a->length == b->length &&
	    memcmp(a->text, b->text, a->length) == 0);
}

/* Which of the tables head is, or NONE. */
static uint32_t
table_of(const smlm_rows_head_t *head)
{
	for (uint32_t i = 0; i < TABLES; i++)
		if (equal_name(&head->table, &tables[i].table) &&
		    head->column_count == tables[i].column_count)
			return (i);
	return (NONE);
}

/*
 * The place of row in the order of adding, or NONE for numbers that no row has, which are
 * those of a page that was read under the head of other columns.
 */
static uint32_t
place_of(const smlm_rows_row_t *row, uint32_t columns)
{
	for (uint32_t i = 1; i < columns; i++)
		if (row->numbers[i] != row->numbers[0])
			return (NONE);
	return ((uint32_t)row->numbers[0]);
}

/* What one reading of the range gives a fetch. */
static void
fetch(const smlm_rows_range_t *range)
{
	smlm_rows_walk_t walk = smlm_rows_walk(range);
	smlm_rows_row_t row;
	uint32_t fetched = 0;

	while (smlm_rows_next_table(&walk)) {
		const uint32_t table = table_of(&walk.table);
		uint32_t before = NONE, start_before = 0;

		while (smlm_rows_next_row(&walk, &row)) {
			const uint32_t place = place_of(&row, walk.table.column_count);

			holds("OwnHead", place != NONE);
			holds("OnlyAdded", place < world.rows && !is_in(fetched, place));
			if (smlm_unit_failed(test))
				return;
			fetched |= 1u << place;
			holds("OwnHead", world.row_table[place] == table);
			if (before != NONE) {
				holds("InOrder", world.mixed || before < place);
				holds("StartsApart", world.row_start[place] == 0 ||
				    (row.start == start_before) ==
				    (world.row_start[place] == world.row_start[before]));
			}
			before = place;
			start_before = row.start;
		}
	}
	holds("PagesStay", (world.written & ~fetched) == 0);
}

/* The number that a head of this start's or an earlier one's states; 0 for another page. */
static uint32_t
number_in(uint32_t unit, uint32_t reading)
{
	const smlm_kept_page_t *head =
	    &world.memory.cells[unit * PAGES].range[reading];

	return (kept_bytes_is_whole(head) && head->bytes[4] == 1 ? head->bytes[6] : 0);
}

/*
 * Two heads behind one another are of one start if the reader takes them for that, each
 * page of rows is of the start of its unit's head, and no two starts have one number.
 */
static void
heads_tell_starts(void)
{
	uint32_t start_of[UNITS + 1] = { 0 };

	for (uint32_t unit = 0; unit < UNITS; unit++) {
		const uint32_t by = world.cell_start[unit * PAGES];

		for (uint32_t i = 0; by != 0 &&
		    i < world.memory.cells[unit * PAGES].readings; i++) {
			const uint32_t number = number_in(unit, i);

			if (number == 0)
				continue;
			for (uint32_t c = unit * PAGES + 1; c < (unit + 1) * PAGES; c++)
				holds("StartsApart", world.cell_start[c] == 0 ||
				    world.cell_start[c] == by);
			for (uint32_t k = 0; unit > 0 &&
			    k < world.memory.cells[(unit - 1) * PAGES].readings; k++)
				holds("StartsApart", number_in(unit - 1, k) == 0 ||
				    (number == number_in(unit - 1, k) &&
				    number != unit + 1) ==
				    (by == world.cell_start[(unit - 1) * PAGES]));
			holds("NumbersApart", number <= UNITS &&
			    (start_of[number] == 0 || start_of[number] == by));
			if (smlm_unit_failed(test))
				return;
			start_of[number] = by;
		}
	}
}

/* What holds of the memory, over each reading that it may give. */
static void
memory_changed(void)
{
	static smlm_rows_page_t pages[CELLS];
	const smlm_kept_page_t *cells[CELLS];

	for (uint32_t n = 0; range_memory_reading(&world.memory, n, cells); n++) {
		for (uint32_t c = 0; c < CELLS; c++)
			pages[c] = *cells[c];
		fetch(&(smlm_rows_range_t){ .pages = pages, .units = UNITS });
	}
	heads_tell_starts();
}

/* ---- the board ---- */

static bool
writes_rows(void)
{
	return (world.op.work == SMLM_RANGE_WRITE && world.op.slot > 0);
}

/* The rows that op writes; each row of a page is a time and the numbers. */
static uint32_t
rows_in_op(void)
{
	const uint8_t *page = world.op.from;
	uint32_t rows = 0;

	if (!writes_rows())
		return (0);
	for (uint32_t i = 0; i < page[6]; i++)
		rows |= 1u << page[20 + i * 4 * (1 + world.run->column_count) + 4];
	return (rows);
}

/* The cell that op writes has what this start wrote, as far as it has anything. */
static void
cell_is_written(void)
{
	const uint32_t cell = range_cell_of(&world.op);

	world.cell_start[cell] = world.start;
	world.cell_rows[cell] = rows_in_op();
}

static void
unit_is_erased(uint32_t unit)
{
	for (uint32_t c = unit * PAGES; c < (unit + 1) * PAGES; c++) {
		world.cell_start[c] = 0;
		world.cell_rows[c] = 0;
	}
	world.doubtful &= ~(1u << unit);
}

/* ---- the actions ---- */

/*
 * Each does what one of its cases, n, says, or gives false when there are fewer; nothing
 * has changed then, or the caller undoes it.
 */
typedef bool	(action_t)(uint32_t n);

/* A start's pass over cells, where each read in unit refused is refused, or none is. */
static void
passes(const smlm_kept_page_t *const cells[static CELLS], uint32_t refused)
{
	smlm_range_op_t op;

	while (world.log.state == SMLM_ROWS_READING) {
		op = smlm_rows_log_next(&world.log, 0);
		holds("a start reads", op.work == SMLM_RANGE_READ && op.unit < UNITS &&
		    op.slot < PAGES);
		if (smlm_unit_failed(test))
			return;
		if (op.unit != refused)
			memcpy(op.to, cells[range_cell_of(&op)],
			    sizeof(smlm_kept_page_t));
		smlm_rows_log_ended(&world.log, op.unit != refused);
	}
}

/* A start of the n-th table of the bound over the n-th reading, both by one number. */
static bool
starts(uint32_t n, uint32_t refused)
{
	const uint32_t count = (uint32_t)__builtin_popcount(world.left.tables);
	const smlm_kept_page_t *cells[CELLS];
	uint32_t skip = n % count;
	uint32_t table = 0;

	if (world.run != NULL || world.left.starts == 0 ||
	    !range_memory_reading(&world.memory, n / count, cells))
		return (false);
	while (!is_in(world.left.tables, table) || skip-- > 0)
		table++;
	world.found = 0;
	for (uint32_t c = 0; c < CELLS; c++)
		if (kept_bytes_is_whole(cells[c]))
			world.found |= 1u << c / PAGES;
	world.left.starts--;
	world.start++;
	world.run = &tables[table];
	world.now = 0;
	world.open = 0;
	world.rows_left = world.left.rows_of_start == 0 ? world.left.rows :
	    world.left.rows_of_start;
	world.op = (smlm_range_op_t){ .work = SMLM_RANGE_NOTHING };
	smlm_rows_log_begin(&world.log, world.run, UNITS, HZ);
	passes(cells, refused);
	return (true);
}

static bool
start(uint32_t n)
{
	return (starts(n, NONE));
}

/*
 * The read of a unit is refused.  Nothing is written then, and the memory is as it was, so
 * no script goes on from here.  A start that did not come to the unit is as any other.
 */
static bool
start_unread(uint32_t n)
{
	const uint32_t refused = n % UNITS;
	const int32_t row[SMLM_ROWS_COLUMNS_MOST] = { 0 };

	if (world.left.refusals == 0 || !starts(n / UNITS, refused))
		return (false);
	world.left.refusals--;
	if (world.log.state == SMLM_ROWS_FAILED) {
		holds("nothing is written behind a refused read",
		    smlm_rows_log_add(&world.log, row, 0) == SMLM_ROWS_ADD_FAILED &&
		    smlm_rows_log_wake(&world.log) == SMLM_NEVER);
		world.left = (bound_t){ .tables = world.left.tables };
	}
	return (true);
}

/* `Rows.add', at most once in each millisecond. */
static bool
add(uint32_t n)
{
	int32_t row[SMLM_ROWS_COLUMNS_MOST];
	smlm_rows_add_t due = SMLM_ROWS_ADD_TAKEN;

	if (world.run == NULL || world.left.rows == 0 ||
	    world.rows_left == 0 || n != 0)
		return (false);
	if (world.log.state == SMLM_ROWS_FULL)
		due = SMLM_ROWS_ADD_FULL;
	else if (world.log.state == SMLM_ROWS_FAILED)
		due = SMLM_ROWS_ADD_FAILED;
	else if (writes_rows())
		due = SMLM_ROWS_ADD_WAITING;

	for (uint32_t i = 0; i < SMLM_ROWS_COLUMNS_MOST; i++)
		row[i] = (int32_t)world.rows;
	world.now++;
	holds("an add says what becomes of its row",
	    smlm_rows_log_add(&world.log, row, world.now) == due);
	if (due != SMLM_ROWS_ADD_TAKEN)
		return (false);

	world.left.rows--;
	world.rows_left--;
	world.row_start[world.rows] = world.start;
	world.row_table[world.rows] = table_of(world.run);
	world.open |= 1u << world.rows;
	world.rows++;
	return (true);
}

/* BeginErase and BeginWrite, when the open page is due, which the clock goes on to. */
static bool
begin(uint32_t n)
{
	uint64_t wake;

	if (world.run == NULL || n != 0 || world.op.work != SMLM_RANGE_NOTHING)
		return (false);
	wake = smlm_rows_log_wake(&world.log);
	holds("a row that waits is due", world.open == 0 || wake != SMLM_NEVER ||
	    world.log.state != SMLM_ROWS_WRITING);
	if (wake == SMLM_NEVER)
		return (false);
	if (wake > world.now)
		world.now = wake;

	world.op = smlm_rows_log_next(&world.log, world.now);
	holds("an operation is in the range", (world.op.work == SMLM_RANGE_ERASE ||
	    world.op.work == SMLM_RANGE_WRITE) && world.op.unit < UNITS &&
	    world.op.slot < PAGES);
	if (smlm_unit_failed(test) || world.op.work == SMLM_RANGE_ERASE)
		return (true);
	holds("WrittenOnce", world.memory.cells[range_cell_of(&world.op)].clean);
	holds("a page has every row that waits", !writes_rows() ||
	    (world.open & ~rows_in_op()) == 0);
	return (true);
}

/* EraseEnds and WriteEnds. */
static bool
ends(uint32_t n)
{
	uint32_t erased = 0;

	if (world.op.work == SMLM_RANGE_NOTHING ||
	    !range_memory_completes(&world.memory, &world.op, n))
		return (false);

	if (world.op.work == SMLM_RANGE_ERASE) {
		erased = 1u << world.op.unit;
		unit_is_erased(world.op.unit);
	} else {
		cell_is_written();
		world.written |= rows_in_op();
		if (writes_rows())
			world.open = 0;
	}
	world.op.work = SMLM_RANGE_NOTHING;
	smlm_rows_log_ended(&world.log, true);
	memory_changed();
	holds("an erase spares each unit with a whole page", (world.found & erased) == 0);
	return (true);
}

/* The operation leaves of its target what one does that did not complete. */
static bool
breaks_off(uint32_t n)
{
	if (!range_memory_breaks_off(&world.memory, &world.op, n))
		return (false);
	if (world.op.work == SMLM_RANGE_WRITE)
		cell_is_written();
	world.op.work = SMLM_RANGE_NOTHING;
	return (true);
}

static bool
fails(uint32_t n)
{
	if (world.op.work == SMLM_RANGE_NOTHING || world.left.refusals == 0 ||
	    !breaks_off(n))
		return (false);
	world.left.refusals--;
	smlm_rows_log_ended(&world.log, false);
	if (world.log.state == SMLM_ROWS_FAILED)
		world.open = 0;
	memory_changed();
	return (true);
}

/* Between two operations there is one case, and in one there are those of the memory. */
static bool
power_lost(uint32_t n)
{
	if (world.run == NULL)
		return (false);
	if (world.op.work == SMLM_RANGE_NOTHING) {
		world.run = NULL;
		return (n == 0);
	}
	if (world.left.cuts == 0 || !breaks_off(n))
		return (false);
	world.left.cuts--;
	world.run = NULL;
	memory_changed();
	return (true);
}

/* The units that a clear has erased when it is cut in unit cut: the n-th such set. */
static bool
erased_before(uint32_t cut, uint32_t n, uint32_t *erased)
{
#if defined(SMLM_ROWS_SEED_CLEARED_FROM_THE_FIRST)
	/* Seeded fault: a clear begins at the range's first unit. */
	*erased = (1u << cut) - 1;
	return (n == 0);
#elif defined(SMLM_ROWS_SEED_CLEAR_GOES_ON)
	/* Seeded fault: behind a refused erase the clear goes on with the next unit. */
	*erased = (1u << UNITS) - (2u << cut) + n;
	return (n < 1u << cut);
#else
	*erased = (1u << UNITS) - (2u << cut);
	return (n == 0);
#endif
}

static bool
clear(uint32_t n)
{
	if (world.run != NULL || world.left.clears == 0 || n != 0)
		return (false);
	world.left.clears--;
	range_memory_erase(&world.memory);
	for (uint32_t unit = 0; unit < UNITS; unit++)
		unit_is_erased(unit);
	world.written = 0;
	world.mixed = false;
	memory_changed();
	return (true);
}

/* The clear is cut in the erase of unit cut, behind those of the units in erased. */
static void
clear_is_cut(uint32_t cut, uint32_t erased)
{
	smlm_range_op_t erase = { .work = SMLM_RANGE_ERASE };
	uint32_t untouched = 0;
	bool held = false;

	for (uint32_t unit = 0; unit < UNITS; unit++) {
		erase.unit = unit;
		if (is_in(erased, unit)) {
			range_memory_completes(&world.memory, &erase, 0);
			unit_is_erased(unit);
			continue;
		}
		for (uint32_t c = unit * PAGES; c < (unit + 1) * PAGES; c++) {
			if (unit == cut)
				held = held || range_memory_may_be_whole(&world.memory, c);
			else
				untouched |= world.cell_rows[c];
		}
		if (unit == cut)
			range_memory_breaks_off(&world.memory, &erase, 0);
	}
	world.written &= untouched;
	world.mixed = world.mixed ||
	    (held && (world.doubtful & ((1u << cut) - 1)) != 0);
	if (held)
		world.doubtful |= 1u << cut;
}

static bool
clear_cut(uint32_t n)
{
	uint32_t erased;

	if (world.run != NULL || world.left.clears == 0)
		return (false);
	for (uint32_t cut = 0; cut < UNITS; cut++)
		for (uint32_t i = 0; erased_before(cut, i, &erased); i++) {
			if (n-- != 0)
				continue;
			world.left.clears--;
			clear_is_cut(cut, erased);
			memory_changed();
			return (true);
		}
	return (false);
}

static const struct {
	const char	*name;
	action_t	*take;
} actions[] = {
	{ "Start", start },
	{ "StartUnread", start_unread },
	{ "Add", add },
	{ "Begin", begin },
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

/* ---- the cases ---- */

static void
begin_scripts(smlm_unit_t *unit)
{
	test = unit;
	scripts = 0;
	memset(&world, 0, sizeof(world));
	range_memory_erase(&world.memory);
	world.rows = CELLS;
}

static void
run_from_erased(smlm_unit_t *unit, const bound_t *bound)
{
	begin_scripts(unit);
	world.left = *bound;
	go_on();
	printf("  %llu scripts\n", (unsigned long long)scripts);
}

/* Cuts and refusals in a row, up to a full range. */
static void
test_cuts(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.tables = CLIMATE,
		.starts = CUT_STARTS, .rows = 4, .refusals = 1, .cuts = CUTS,
	});
}

/* A start that fills the range by itself, and the one behind it. */
static void
test_full(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.tables = CLIMATE,
		.starts = 2, .rows = UNITS * (PAGES - 1) + 1, .cuts = FULL_CUTS,
	});
}

/* As many starts as the range has units, of a row each, and one that finds it full. */
static void
test_starts(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.tables = CLIMATE,
		.starts = UNITS + 1, .rows = UNITS + 1, .rows_of_start = 1, .cuts = 1,
	});
}

/* Programs with other tables behind one another. */
static void
test_tables(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.tables = CLIMATE | GARDEN | MOTION,
		.starts = 3, .rows = 3, .cuts = 1,
	});
}

/* The command that clears, whole and cut in each erase. */
static void
test_clears(smlm_unit_t *unit)
{
	run_from_erased(unit, &(bound_t){
		.tables = CLIMATE,
		.starts = 3, .rows = 3, .cuts = CLEAR_CUTS, .clears = 2,
	});
}

/* What a page of the range may be at first; a head is one of a number and a table more. */
enum { TORN, OTHER, FIRST_TABLE };

static smlm_rows_page_t
foreign_page(uint32_t cell, uint32_t kind, uint32_t number)
{
	const uint32_t table = kind - FIRST_TABLE;
	const char *const names[2][5] = {
		{ "logger", "climate", "warm", "wet" },
		{ "logger", "motion", "x", "y", "z" },
	};
	const int32_t row = (int32_t)cell;
	smlm_rows_page_t page;

	memset(&page, 0, sizeof(page));
	if (kind == OTHER) {
		page.bytes[4] = 9;
		kept_bytes_seal(&page);
	} else if (kind >= FIRST_TABLE && cell % PAGES == 0) {
		rows_bytes_head(&page, number, names[table], 4 + table);
	} else if (kind >= FIRST_TABLE) {
		rows_bytes_begin(&page, 2 + table, 0, 0);
		rows_bytes_add(&page, 0, (int32_t[]){ row, row, row });
	}
	return (page);
}

/* The n-th way for the first two pages of unit to be, and no way past the last. */
static bool
begin_unit(uint32_t unit, uint32_t n)
{
	enum { ROWS_KINDS = FIRST_TABLE + 2, HEADS = FIRST_TABLE + 2 * UNITS };
	const uint32_t cell = unit * PAGES;
	const uint32_t rows = n % ROWS_KINDS;
	const uint32_t head = n / ROWS_KINDS;
	const uint32_t head_kind = head < FIRST_TABLE ? head :
	    FIRST_TABLE + (head - FIRST_TABLE) % 2;
	smlm_rows_page_t page;

	if (head >= HEADS)
		return (false);
	for (uint32_t i = 0; i < PAGES; i++) {
		page = foreign_page(cell + i, i == 0 ? head_kind : i == 1 ? rows : TORN,
		    (head - FIRST_TABLE) / 2 + 1);
		range_memory_put(&world.memory, cell + i, &page);
	}
	world.row_table[cell + 1] = NONE;
	if (rows >= FIRST_TABLE && rows == head_kind) {
		world.row_table[cell + 1] = rows == FIRST_TABLE ? 0 : 2;
		world.cell_rows[cell + 1] = 1u << (cell + 1);
		world.written |= 1u << (cell + 1);
	}
	return (true);
}

/* The units without a whole page before one that has one. */
static uint32_t
empty_before_others(void)
{
	uint32_t empty = 0, doubtful = 0;

	for (uint32_t unit = 0; unit < UNITS; unit++) {
		bool held = false;

		for (uint32_t c = unit * PAGES; c < (unit + 1) * PAGES; c++)
			held = held || range_memory_may_be_whole(&world.memory, c);
		if (held)
			doubtful |= empty;
		else
			empty |= 1u << unit;
	}
	return (doubtful);
}

static void
run_from_foreign(smlm_unit_t *unit, const bound_t *bound)
{
	uint32_t ways = 0;
	uint64_t all = 0;

	begin_scripts(unit);
	while (begin_unit(0, ways))
		ways++;
	for (uint32_t n = 0; n < ways * ways * ways && !smlm_unit_failed(unit); n++) {
		begin_scripts(unit);
		begin_unit(0, n % ways);
		begin_unit(1, n / ways % ways);
		begin_unit(2, n / ways / ways);
		world.doubtful = empty_before_others();
		memory_changed();
		world.left = *bound;
		go_on();
		all += scripts;
	}
	printf("  %llu scripts\n", (unsigned long long)all);
}

/* A range that begins with any bytes. */
static void
test_foreign(smlm_unit_t *unit)
{
	static_assert(UNITS == 3);
	run_from_foreign(unit, &(bound_t){
		.tables = CLIMATE, .starts = FOREIGN_STARTS, .rows = FOREIGN_STARTS,
		.cuts = 1,
	});
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_cuts),
	SMLM_UNIT_CASE(test_full),
	SMLM_UNIT_CASE(test_starts),
	SMLM_UNIT_CASE(test_tables),
	SMLM_UNIT_CASE(test_clears),
	SMLM_UNIT_CASE(test_foreign),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
