/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The record of what is bound: bound.h.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdckdint.h>
#include <stdint.h>

#include "bound.h"
#include "devices.h"
#include "engine.h"
#include "load.h"
#include "smlm_image.h"
#include "smlmicro.h"

static_assert(SMLM_NAME_BYTES_MAX == SMLM_IMAGE_GREATEST_DEVICE_NAME,
    "a request can hold every name of a board's table");
static_assert(SMLM_IMAGE_GREATEST_NEEDS <= UINT8_MAX,
    "a row counts the devices of its process in a byte");

#if defined(SMLM_BOUND_COUNTS_PASSES) || defined(SMLM_BOUND_SEED_WHOLE_BY_ITSELF)
/* The test's own, which counts the passes over the record. */
void	smlm_bound_passes(void);
#define	PASS()	smlm_bound_passes()
#else
#define	PASS()	((void)0)
#endif

/* A device as the rules compare it, whichever part of the record has it. */
typedef struct {
	const smlm_device_t	*entry;
	const int64_t		*parameters;
	const uint8_t		*strings;
	const uint8_t		*field;
	uint32_t		 field_bytes;
	uint32_t		 holder;	/* an SMLM_HOLDER_ constant */
	uint32_t		 app;
	uint32_t		 need;
	bool			 setting;
} bound_t;

/*
 * A walk over the parameters of a device that are of its identity: the one it
 * is at, and where the string of that starts, or of the next that is one.
 */
typedef struct {
	const bound_t	*of;
	uint32_t	 index;
	uint32_t	 string;
} identity_t;

/*
 * A walk over what a device is compared with, in this order: the rows that
 * count, the first bindings of the policy, and the rows of the load that its
 * requests took, since one that a binding took stands among the bindings.  row is
 * the next one, the need-th of its app; binding the next of the bindings; and own
 * says that the rows are the load's.
 */
typedef struct {
	const smlm_binding_load_t	*load;
	const smlm_held_t		*row;
	uint32_t			 need;
	uint32_t			 bindings;
	uint32_t			 binding;
	bool				 own;
} walk_t;

/* What is in force at a unit: the devices that count and those of the load. */
typedef struct {
	const smlm_binding_load_t	*load;
	uint32_t			 unit;
} in_force_t;

/* Where two devices contend: what each takes there, its entry or a pad. */
typedef struct {
	const smlm_device_t	*first;
	const smlm_device_t	*second;
} meeting_t;

/* The rules on what is in use, in the order in which they are judged. */
typedef enum {
	FREE,
	FIRMWARE_UNIT,
	PIN_IN_USE,
	PLACES_TAKEN,
	IDENTITY_IN_USE,
	WHOLE_HAS_OTHER_VALUES,
} use_t;

static void		 copy_name(smlm_name_t *to, const uint8_t *from,
    uint32_t bytes);
static bool		 same_name(const char *asked, uint32_t bytes,
    const char *name);
static bool		 share_pin(const smlm_unit_t *a, const smlm_unit_t *b);
static bool		 one_whole(const smlm_unit_t *a, const smlm_unit_t *b);
static bool		 firmware_uses(const smlm_board_t *board,
    const smlm_unit_t *unit);
static const smlm_device_t *pad_at(const smlm_board_t *board,
    const smlm_kind_t *kind, const int64_t values[], uint32_t index);
static const smlm_device_t *thing_at(const smlm_board_t *board,
    const bound_t *by, uint32_t index);
static bool		 in_the_way(const smlm_board_t *board,
    const meeting_t *at, bool pad);
static bool		 contend(const smlm_board_t *board, const bound_t *a,
    const bound_t *b, meeting_t *at);
static bool		 at_identity(identity_t *walk);
static bool		 same_identity(const bound_t *a, const bound_t *b);
static bool		 same_values(const bound_t *a, const bound_t *b);
static bool		 whole_differs(const smlm_board_t *board,
    const bound_t *a, const bound_t *b);
static bool		 has_strings(const smlm_kind_t *kind);
static const smlm_board_t *board_of(const smlm_binding_load_t *load);
static uint32_t		 app_of(const smlm_binding_load_t *load);
static uint32_t		 rows_before(const smlm_binding_load_t *load,
    const smlm_held_t *held);
static uint32_t		 string_bytes(const smlm_kind_t *kind,
    const int64_t values[]);
static size_t		 round_up(size_t bytes);
static smlm_held_t	*lend_row(const smlm_binding_load_t *load,
    const smlm_device_t *entry, smlm_device_refusal_t *refusal);
static bool		 lend_strings(const smlm_binding_load_t *load,
    const smlm_device_t *entry, const int64_t values[],
    smlm_device_refusal_t *refusal);
static walk_t		 walk_of(const smlm_binding_load_t *load,
    uint32_t bindings);
static bool		 next_bound(walk_t *walk, bound_t *out);
static uint32_t		 places_taken(const smlm_binding_load_t *load,
    uint32_t bindings, const smlm_device_t *entry);
static use_t		 use_of(const smlm_binding_load_t *load,
    uint32_t bindings, const bound_t *candidate, const smlm_device_t **at,
    bound_t *holder);
static bool		 may_name(const smlm_policy_t *policy, uint32_t device);
static const smlm_device_t *entry_named(const smlm_board_t *board,
    const smlm_kind_t *kind, const char *name, uint32_t bytes);
static uint32_t		 pad_breaks(const smlm_binding_load_t *load,
    const smlm_parameter_t *parameter, const smlm_device_t *pad, bool asked,
    const smlm_device_t **at);
static bool		 pads_stand(const smlm_binding_load_t *load,
    const smlm_kind_t *kind, const int64_t values[]);
static const smlm_device_t *asked_entry(const smlm_binding_load_t *load,
    const smlm_kind_t *kind, const smlm_name_t *name, uint32_t rule,
    smlm_device_refusal_t *refusal);
static const smlm_binding_t *binding_of(const smlm_policy_t *policy,
    const smlm_ask_t *ask);
static void		 take_row(smlm_binding_load_t *load, const smlm_ask_t *ask,
    uint32_t place, smlm_held_t *row);
static bool		 bind_by_policy(smlm_binding_load_t *load,
    const smlm_ask_t *ask, const smlm_binding_t *b,
    smlm_device_refusal_t *refusal);
static int64_t		 value_at(const smlm_ask_t *ask, uint32_t index);
static bool		 pad_name_whole(const uint8_t *name, uint32_t bytes);
static bool		 leaves_out(const smlm_parameter_t *parameter,
    uint32_t bytes);
static uint32_t		 asked_values(const smlm_ask_t *ask,
    const smlm_device_t *entry, int64_t values[]);
static bool		 find_pads(const smlm_binding_load_t *load,
    const smlm_ask_t *ask, const smlm_device_t *entry, int64_t values[],
    smlm_device_refusal_t *refusal);
static bool		 pads_admitted(const smlm_binding_load_t *load,
    const smlm_kind_t *kind, const int64_t values[],
    smlm_device_refusal_t *refusal);
static const smlm_held_t *next_row(const smlm_binding_load_t *load,
    const smlm_held_t *row);
static const smlm_held_t *row_in_force(const in_force_t *of, uint32_t index);
static uint32_t		 count_in_force(const in_force_t *of);
static void		 binding_in_force(const void *of, uint32_t index,
    smlm_unit_binding_t *out);
static bool		 bind_to_entry(smlm_binding_load_t *load,
    const smlm_ask_t *ask, const smlm_device_t *entry,
    smlm_device_refusal_t *refusal);
static bool		 bind_by_request(smlm_binding_load_t *load,
    const smlm_ask_t *ask, smlm_device_refusal_t *refusal);
static void		 refuse(smlm_device_refusal_t *refusal, uint32_t rule,
    const smlm_board_t *board, const smlm_device_t *entry,
    const bound_t *holder);

static const smlm_board_t *
board_of(const smlm_binding_load_t *load)
{
	return (smlm_engine_bound(load->engine)->board);
}

/*
 * The number that the load's app gets, which no row that counts has.  It is the
 * engine's next one, so this holds only until the engine has taken the app.
 */
static uint32_t
app_of(const smlm_binding_load_t *load)
{
	return (smlm_engine_apps(load->engine));
}

/*
 * How many rows of the load stand before held, one of them, which is the number
 * of its need; or all of them for NULL, the number of the need that is next.
 */
static uint32_t
rows_before(const smlm_binding_load_t *load, const smlm_held_t *held)
{
	uint32_t count = 0;

	for (const smlm_held_t *row = load->first; row != held;
	    row = row->after)
		count++;
	return (count);
}

/* Whether kind has a parameter that is a string of bytes. */
static bool
has_strings(const smlm_kind_t *kind)
{
	for (uint32_t i = 0; i < kind->parameter_count; i++)
		if (kind->parameters[i].sort == SMLM_SORT_STRING)
			return (true);
	return (false);
}

/*
 * The bytes of the strings among values, those of a device of kind.  A length
 * that no entry admits, which is refused as soon as the values are judged, adds
 * none, so the sum is far below 2^32.
 */
static uint32_t
string_bytes(const smlm_kind_t *kind, const int64_t values[])
{
	uint32_t bytes = 0;

	for (uint32_t i = 0; i < kind->parameter_count; i++)
		if (kind->parameters[i].sort == SMLM_SORT_STRING &&
		    values[i] >= 0 &&
		    values[i] <= SMLM_IMAGE_GREATEST_STRING_BYTES)
			bytes += (uint32_t)values[i];
	return (bytes);
}

/* bytes rounded up to SMLM_ARENA_ALIGN; bytes is far below SIZE_MAX. */
static size_t
round_up(size_t bytes)
{
	return ((bytes + SMLM_ARENA_ALIGN - 1) & ~(size_t)(SMLM_ARENA_ALIGN - 1));
}

/* The bytes of the row of a device of kind with these values. */
static size_t
row_bytes(const smlm_kind_t *kind, const int64_t values[])
{
	return (sizeof(smlm_held_t) + kind->parameter_count * sizeof(int64_t) +
	    round_up(string_bytes(kind, values)));
}

size_t
smlm_place_bytes(const smlm_device_t *entry, const int64_t values[])
{
	const smlm_storage_t *storage = &entry->storage;

#ifndef SMLM_BOUND_SEED_COUNT_LEFT_OUT
	return (smlm_storage_bytes(storage, storage->each == 0 ? 0 :
	    (uint32_t)values[storage->counted]));
#else
	/* Seeded fault: a place is as large as one that counts nothing. */
	(void)values;
	return (smlm_storage_bytes(storage, 0));
#endif
}

size_t
smlm_binding_bytes(const smlm_device_t *entry, const int64_t values[])
{
	/* A place is at most half of what an address reaches. */
	return (row_bytes(entry->kind, values) + smlm_place_bytes(entry, values));
}

size_t
smlm_rows_bytes(const smlm_binding_load_t *load)
{
	size_t bytes = 0;

	/* The funnel lent each of them, so the sum fits an arena. */
	for (const smlm_held_t *row = load->first; row != NULL;
	    row = row->after)
		bytes += row_bytes(row->entry->kind, smlm_held_values(row));
	return (bytes);
}

/* The bytes of the storage of the place that row has. */
static size_t
row_storage(const smlm_held_t *row)
{
#ifdef SMLM_BOUND_SEED_SIZE_OF_IMAGE
	/* Seeded fault: the count is read in the image again. */
	if (row->asked != NULL && row->entry->storage.each != 0)
		return (smlm_storage_bytes(&row->entry->storage,
		    smlm_load_le(row->asked + row->entry->storage.counted *
		    SMLM_IMAGE_REQUEST_VALUE_SIZE,
		    SMLM_IMAGE_REQUEST_VALUE_LOW_SIZE)));
#endif
#ifdef SMLM_BOUND_SEED_EVERY_PLACE
	/* Seeded fault: a binding takes all the places of its entry. */
	return (row->entry->places *
	    smlm_place_bytes(row->entry, smlm_held_values(row)));
#endif
	return (smlm_place_bytes(row->entry, smlm_held_values(row)));
}

bool
smlm_places_size(const smlm_binding_load_t *load, size_t *bytes)
{
	size_t sum = 0;

	for (const smlm_held_t *row = load->first; row != NULL;
	    row = row->after)
#ifndef SMLM_BOUND_SEED_SUM_WRAPS
		if (ckd_add(&sum, sum, row_storage(row)))
			return (false);
#else
		/* Seeded fault: the sum that a 32-bit core keeps. */
		sum = (uint32_t)(sum + row_storage(row));
#endif
	*bytes = sum;
	return (true);
}

void
smlm_places_store(smlm_binding_load_t *load, uint8_t *storage,
    const uint8_t *end)
{
	uint8_t *at = storage;

	for (smlm_held_t *row = load->first; row != NULL; row = row->after) {
		if (!smlm_device_stores(row->entry))
			continue;
#ifndef SMLM_BOUND_SEED_STORAGE_SHARED
		row->state = at;
#else
		/* Seeded fault: the places of a load share their bytes. */
		row->state = storage;
#endif
		at += row_storage(row);
	}
#ifndef SMLM_BOUND_SEED_SUM_WRAPS
	/* A layout without the places would lend out the app's own tables. */
	if (at != end)
		__builtin_trap();
#else
	(void)end;
#endif
}

/*
 * The load's next row, which says that it is of entry and nothing else yet, with
 * room up to the end of its values; or NULL with *refusal complete.
 */
static smlm_held_t *
lend_row(const smlm_binding_load_t *load, const smlm_device_t *entry,
    smlm_device_refusal_t *refusal)
{
	smlm_held_t *row = smlm_engine_lend(load->engine, sizeof(smlm_held_t) +
	    entry->kind->parameter_count * sizeof(int64_t));

	if (row == NULL)
		refuse(refusal, SMLM_RULE_ROW_FINDS_NO_ROOM, board_of(load),
		    entry, NULL);
	else
		row->entry = entry;
	return (row);
}

/*
 * Whether the row that was lent last has room for the strings among values,
 * which the funnel lends behind it; else false with *refusal complete.
 */
static bool
lend_strings(const smlm_binding_load_t *load, const smlm_device_t *entry,
    const int64_t values[], smlm_device_refusal_t *refusal)
{
	const uint32_t bytes = string_bytes(entry->kind, values);

	if (bytes == 0 || smlm_engine_lend(load->engine, round_up(bytes)) != NULL)
		return (true);
	refuse(refusal, SMLM_RULE_ROW_FINDS_NO_ROOM, board_of(load), entry,
	    NULL);
	return (false);
}

/* Copies the strings of a device of kind behind its values, in their room. */
static void
copy_strings(const smlm_kind_t *kind, int64_t values[], const uint8_t *from)
{
	uint8_t *to = (uint8_t *)&values[kind->parameter_count];
	uint32_t bytes = 0;

	for (uint32_t i = 0; i < kind->parameter_count; i++)
		if (kind->parameters[i].sort == SMLM_SORT_STRING)
			bytes += (uint32_t)values[i];
	for (uint32_t i = 0; i < bytes; i++)
		to[i] = from[i];
}

const uint8_t *
smlm_held_strings(const smlm_held_t *held)
{
	const smlm_kind_t *kind = held->entry->kind;

	return (has_strings(kind) ? (const uint8_t *)
	    &smlm_held_values(held)[kind->parameter_count] : NULL);
}

/* The start of a name that is longer than a copy holds, whose bytes say so. */
static void
copy_name(smlm_name_t *to, const uint8_t *from, uint32_t bytes)
{
	*to = (smlm_name_t){ .bytes = bytes <= SMLM_NAME_BYTES_MAX ? bytes :
	    SMLM_NAME_BYTES_MAX + 1 };
	for (uint32_t i = 0; i < bytes && i < SMLM_NAME_BYTES_MAX; i++)
		to->untrusted[i] = (char)from[i];
}

/*
 * Whether the name of so many bytes at asked, more than are there for one that
 * was cut, is name, which a zero byte ends.
 */
static bool
same_name(const char *asked, uint32_t bytes, const char *name)
{
	uint32_t i;

	if (bytes > SMLM_NAME_BYTES_MAX)
		return (false);
	for (i = 0; i < bytes; i++)
		if (name[i] == '\0' || name[i] != asked[i])
			return (false);
	return (name[i] == '\0');
}

static bool
share_pin(const smlm_unit_t *a, const smlm_unit_t *b)
{
	for (uint32_t i = 0; i < a->pin_count; i++)
		for (uint32_t j = 0; j < b->pin_count; j++)
			if (a->pins[i] == b->pins[j])
				return (true);
	return (false);
}

/* Whether two units, or a unit and itself, are parts of one whole. */
static bool
one_whole(const smlm_unit_t *a, const smlm_unit_t *b)
{
	return (a->whole != 0 && a->whole == b->whole);
}

/* Whether unit is the firmware's own, or shares a pin or a whole with one that is. */
static bool
firmware_uses(const smlm_board_t *board, const smlm_unit_t *unit)
{
	const smlm_unit_t *own;

#ifdef SMLM_BOUND_SEED_FIRMWARE_UNIT
	/* Seeded fault: an app holds what the firmware uses. */
	return (board == NULL || unit == NULL);
#endif
	if (unit->firmware != 0)
		return (true);
	for (uint32_t i = 0; i < board->unit_count; i++) {
		own = &board->units[i];
		if (own->firmware == 0)
			continue;
		if (share_pin(own, unit))
			return (true);
#ifndef SMLM_BOUND_SEED_WHOLE_OF_MARKED_UNIT
		/* Seeded fault: without this, the mark is its unit's alone. */
		if (one_whole(own, unit))
			return (true);
#endif
	}
	return (false);
}

/*
 * The pad that the parameter at index names among values, by its place; null for
 * a parameter that names none, for a pad that is left out and for any other place
 * that is none of the table.  A binding of the policy is the host's, which may
 * have changed it since it was judged, so the place is read once and held to the
 * table.
 */
static const smlm_device_t *
pad_at(const smlm_board_t *board, const smlm_kind_t *kind,
    const int64_t values[], uint32_t index)
{
	int64_t place;

	if (kind->parameters[index].sort != SMLM_SORT_PAD)
		return (NULL);
	place = values[index];
	return (place >= 0 && place < board->device_count ?
	    &board->devices[place] : NULL);
}

/*
 * What a device takes of the board: its entry at index 0, and behind it, one for
 * each parameter, the pad that this names, or null.
 */
static const smlm_device_t *
thing_at(const smlm_board_t *board, const bound_t *by, uint32_t index)
{
	return (index == 0 ? by->entry :
	    pad_at(board, by->entry->kind, by->parameters, index - 1));
}

/*
 * Whether two things of the board exclude each other: units that share a pin, or
 * one unit where one of the two is a pad.
 */
static bool
in_the_way(const smlm_board_t *board, const meeting_t *at, bool pad)
{
#ifdef SMLM_BOUND_SEED_PAD_BY_NAME
	/* Seeded fault: a pad is compared by its name and not by its pins. */
	if (pad)
		return (at->first == at->second);
#endif
	if (at->first->unit == at->second->unit)
		return (pad);
	return (share_pin(&board->units[at->first->unit],
	    &board->units[at->second->unit]));
}

/*
 * Whether what one device takes and what another does, or the same one, are in
 * each other's way, and *at is then where.
 */
static bool
contend(const smlm_board_t *board, const bound_t *a, const bound_t *b,
    meeting_t *at)
{
	for (uint32_t i = 0; i <= a->entry->kind->parameter_count; i++) {
		at->first = thing_at(board, a, i);
		if (at->first == NULL)
			continue;
		/* A device beside itself: each two of its things once. */
		for (uint32_t j = a == b ? i + 1 : 0;
		    j <= b->entry->kind->parameter_count; j++) {
			at->second = thing_at(board, b, j);
#ifdef SMLM_BOUND_SEED_PAD_NOT_HELD
			/* Seeded fault: the record holds no pad. */
			if (a != b && j != 0)
				continue;
#endif
			if (at->second != NULL &&
			    in_the_way(board, at, i != 0 || j != 0))
				return (true);
		}
	}
	return (false);
}

/*
 * Moves walk to the parameter of the identity that it is at or that comes next;
 * false where none does.
 */
static bool
at_identity(identity_t *walk)
{
	const smlm_kind_t *kind = walk->of->entry->kind;
	const int64_t *values = walk->of->parameters;

	while (walk->index < kind->parameter_count &&
	    kind->parameters[walk->index].identity == 0) {
		if (kind->parameters[walk->index].sort == SMLM_SORT_STRING)
			walk->string += (uint32_t)values[walk->index];
		walk->index++;
	}
	return (walk->index < kind->parameter_count);
}

/*
 * Whether two devices of one unit have one identity: the values of the
 * parameters that their kinds take it from, in their order, a string by its
 * length and its bytes.  A kind without such a parameter has none, and its
 * devices are told apart by their entries.
 */
static bool
same_identity(const bound_t *a, const bound_t *b)
{
	identity_t x = { .of = a }, y = { .of = b };
	uint32_t bytes, compared = 0, sort;
	bool more;

	for (;;) {
		more = at_identity(&x);
		if (at_identity(&y) != more)
			return (false);
		if (!more)
			return (compared != 0);
		sort = a->entry->kind->parameters[x.index].sort;
		if (sort != b->entry->kind->parameters[y.index].sort ||
		    a->parameters[x.index] != b->parameters[y.index])
			return (false);
		if (sort == SMLM_SORT_STRING) {
			/* b's own: a may be a binding, which the host can write. */
			bytes = (uint32_t)b->parameters[y.index];
#ifndef SMLM_BOUND_SEED_IDENTITY_OF_LENGTH
			/* Seeded fault: without this, the lengths alone are. */
			if (__builtin_memcmp(a->strings + x.string,
			    b->strings + y.string, bytes) != 0)
				return (false);
#endif
			x.string += bytes;
			y.string += bytes;
		}
		x.index++;
		y.index++;
		compared++;
	}
}

/*
 * Whether two devices have the same values: as many, each of one form in both
 * kinds and equal, a string by its length and its bytes, which lie one string
 * after another in the order of the parameters.  How many bytes that is, b says: a
 * request's values are the load's own, and a may be a binding, which the host can
 * write.
 */
static bool
same_values(const bound_t *a, const bound_t *b)
{
	const smlm_kind_t *x = a->entry->kind, *y = b->entry->kind;
	uint32_t bytes;

	if (x->parameter_count != y->parameter_count)
		return (false);
	for (uint32_t i = 0; i < x->parameter_count; i++) {
#ifndef SMLM_BOUND_SEED_WHOLE_OF_ANY_FORM
		/* Seeded fault: without this, a length is any number. */
		if (x->parameters[i].sort != y->parameters[i].sort)
			return (false);
#endif
		if (a->parameters[i] != b->parameters[i])
			return (false);
	}
	bytes = string_bytes(y, b->parameters);
	return (bytes == 0 ||
	    __builtin_memcmp(a->strings, b->strings, bytes) == 0);
}

/* Whether two devices are at parts of one whole and state other values of it. */
static bool
whole_differs(const smlm_board_t *board, const bound_t *a, const bound_t *b)
{
#ifdef SMLM_BOUND_SEED_WHOLE_OF_TWO_VALUES
	/* Seeded fault: a whole is configured twice. */
	return (board == NULL);
#endif
#ifdef SMLM_BOUND_SEED_WHOLE_WITHIN_ONE_APP
	/* Seeded fault: the parts that two apps hold are not compared. */
	if (a->holder != b->holder)
		return (false);
#endif
	return (one_whole(&board->units[a->entry->unit],
	    &board->units[b->entry->unit]) && !same_values(a, b));
}

/* The walk over the record beside the first bindings of the load's policy. */
static walk_t
walk_of(const smlm_binding_load_t *load, uint32_t bindings)
{
	PASS();
	return ((walk_t){ .load = load,
	    .row = smlm_engine_bound(load->engine)->first,
	    .bindings = bindings });
}

/* Moves walk on by one device, which is *out, or returns false at its end. */
static bool
next_bound(walk_t *walk, bound_t *out)
{
	const smlm_binding_load_t *load = walk->load;
	const smlm_binding_t *binding;
	const smlm_held_t *row;

	if (walk->row == NULL && walk->binding < walk->bindings) {
		binding = &load->policy->bindings[walk->binding++];
		*out = (bound_t){
		    .entry = &board_of(load)->devices[binding->device],
		    .parameters = binding->parameters,
		    .strings = binding->strings,
		    .setting = binding->owner == SMLM_OWNER_APP,
		    .field = (const uint8_t *)binding->field,
		    .field_bytes = smlm_name_bytes(binding->field),
		    .holder = SMLM_HOLDER_THIS_APP, .need = SMLM_NONE };
		return (true);
	}
	if (walk->row == NULL && !walk->own) {
		walk->own = true;
		walk->row = load->first;
	}
	while (walk->own && walk->row != NULL && walk->row->binding != 0) {
		walk->row = walk->row->after;
		walk->need++;
	}
	row = walk->row;
	if (row == NULL)
		return (false);
	*out = (bound_t){ .entry = row->entry,
	    .parameters = smlm_held_values(row),
	    .strings = smlm_held_strings(row),
	    .setting = smlm_held_setting(row),
	    .field = row->field, .field_bytes = row->field_bytes,
	    .need = walk->need,
	    .holder = walk->own ? SMLM_HOLDER_THIS_APP : SMLM_HOLDER_APP,
	    .app = walk->own ? 0 : row->app };
	walk->row = row->after;
	walk->need = row->after != NULL && row->after->app == row->app ?
	    walk->need + 1 : 0;
	return (true);
}

/*
 * The places of entry that are taken.  Nothing gives one back but a load that
 * is refused whole, and they are taken in their order, so this is the number of
 * the first that is free.
 */
static uint32_t
places_taken(const smlm_binding_load_t *load, uint32_t bindings,
    const smlm_device_t *entry)
{
	walk_t walk = walk_of(load, bindings);
	uint32_t taken = 0;
	bound_t other;

	while (next_bound(&walk, &other))
		taken += other.entry == entry;
	return (taken);
}

/*
 * What keeps candidate from being bound beside the record with the first
 * bindings of the policy, with *holder one of those that do, itself among them.
 * *at is what it cannot have, its entry or a pad, and the entry of *holder what
 * is in the way.  The rules are judged in their order: the values of a whole are
 * compared in the pass that looks for the identity, and one device with this
 * identity, wherever it stands, comes before the first with other values.
 */
static use_t
use_of(const smlm_binding_load_t *load, uint32_t bindings,
    const bound_t *candidate, const smlm_device_t **at, bound_t *holder)
{
	const smlm_board_t *board = board_of(load);
	const uint32_t things = candidate->entry->kind->parameter_count + 1;
	meeting_t meeting;
	bound_t other;
	walk_t walk;
	use_t use = FREE;

	for (uint32_t i = 0; i < things; i++) {
		*at = thing_at(board, candidate, i);
		if (*at != NULL && firmware_uses(board, &board->units[(*at)->unit])) {
			*holder = (bound_t){ .holder = SMLM_HOLDER_FIRMWARE };
			return (FIRMWARE_UNIT);
		}
	}
#ifdef SMLM_BOUND_SEED_PIN_OF_TWO_UNITS
	/* Seeded fault: two units have one pin. */
	(void)meeting;
	(void)contend;
#else
	for (walk = walk_of(load, bindings); next_bound(&walk, &other);)
		if (contend(board, candidate, &other, &meeting)) {
			*at = meeting.first;
			*holder = other;
			holder->entry = meeting.second;
			return (PIN_IN_USE);
		}
	if (contend(board, candidate, candidate, &meeting)) {
		*at = meeting.second;
		*holder = *candidate;
		holder->entry = meeting.first;
		return (PIN_IN_USE);
	}
#endif
	*at = candidate->entry;
#ifndef SMLM_BOUND_SEED_PLACE_OF_TWO
	/* Seeded fault: without this, two needs hold one device. */
	if (places_taken(load, bindings, candidate->entry) >=
	    candidate->entry->places)
		for (walk = walk_of(load, bindings); next_bound(&walk, &other);)
			if (other.entry == candidate->entry) {
				*holder = other;
				return (PLACES_TAKEN);
			}
#endif
#ifdef SMLM_BOUND_SEED_WHOLE_BY_ITSELF
	/* Seeded fault: the record is passed over once more for a whole. */
	for (walk = walk_of(load, bindings); next_bound(&walk, &other);)
		if (whole_differs(board, &other, candidate))
			break;
#endif
	for (walk = walk_of(load, bindings); next_bound(&walk, &other);) {
#ifdef SMLM_BOUND_SEED_IDENTITY_OF_TWO
		/* Seeded fault: two devices have one address. */
		(void)same_identity;
#else
		if (other.entry->unit == candidate->entry->unit &&
		    same_identity(&other, candidate)) {
			*holder = other;
			return (IDENTITY_IN_USE);
		}
#endif
		if (use == FREE && whole_differs(board, &other, candidate)) {
			*holder = other;
			use = WHOLE_HAS_OTHER_VALUES;
		}
	}
	return (use);
}

/* Completes *refusal, whose need and names are set. */
static void
refuse(smlm_device_refusal_t *refusal, uint32_t rule, const smlm_board_t *board,
    const smlm_device_t *entry, const bound_t *holder)
{
	refusal->rule = rule;
	refusal->entry = entry == NULL ? SMLM_NONE :
	    (uint32_t)(entry - board->devices);
	refusal->holder_entry = SMLM_NONE;
	if (holder == NULL)
		return;
	refusal->holder = holder->holder;
	if (holder->holder == SMLM_HOLDER_FIRMWARE)
		return;
	refusal->holder_app = holder->app;
	refusal->holder_need = holder->need;
	refusal->holder_setting = holder->setting;
	refusal->holder_entry = (uint32_t)(holder->entry - board->devices);
	copy_name(&refusal->holder_field, holder->field, holder->field_bytes);
}

bool
smlm_policy_stands(const smlm_binding_load_t *load,
    smlm_device_refusal_t *refusal)
{
	static const uint32_t rules[] = {
		[FIRMWARE_UNIT] = SMLM_RULE_FIRMWARE_UNIT_BOUND,
		[PIN_IN_USE] = SMLM_RULE_PIN_BOUND_TWICE,
		[PLACES_TAKEN] = SMLM_RULE_PLACES_EXCEEDED,
		[IDENTITY_IN_USE] = SMLM_RULE_IDENTITY_BOUND_TWICE,
		[WHOLE_HAS_OTHER_VALUES] = SMLM_RULE_WHOLE_CONFIGURED_TWICE,
	};
	const smlm_board_t *board = board_of(load);
	const smlm_policy_t *policy = load->policy;
	const uint32_t entries = board == NULL ? 0 : board->device_count;
	const smlm_binding_t *b;
	const smlm_device_t *at;
	bound_t candidate, holder;
	use_t use;

	*refusal = (smlm_device_refusal_t){ .rule = SMLM_RULE_NONE };
	if ((policy->bindings == NULL && policy->binding_count != 0) ||
	    (policy->entries == NULL && policy->entry_count != 0 &&
	    policy->entry_count != SMLM_EVERY_ENTRY)) {
		refuse(refusal, SMLM_RULE_BINDING_REFUSED, board, NULL, NULL);
		return (false);
	}
	for (uint32_t i = 0; i < policy->binding_count; i++) {
		b = &policy->bindings[i];
		refusal->need = i;
		refusal->setting = b->owner == SMLM_OWNER_APP;
		candidate = (bound_t){ .entry = b->device < entries ?
		    &board->devices[b->device] : NULL,
		    .parameters = b->parameters, .strings = b->strings,
		    .field = (const uint8_t *)b->field,
		    .field_bytes = b->field == NULL ? 0 :
		    smlm_name_bytes(b->field), .holder = SMLM_HOLDER_THIS_APP,
		    .need = SMLM_NONE, .setting = b->owner == SMLM_OWNER_APP };
		if (b->field != NULL)
			copy_name(&refusal->field, (const uint8_t *)b->field,
			    smlm_name_bytes(b->field));
		if (b->field == NULL || candidate.entry == NULL ||
		    b->parameter_count != candidate.entry->kind->parameter_count ||
		    (b->parameters == NULL && b->parameter_count != 0) ||
		    (b->strings == NULL &&
		    has_strings(candidate.entry->kind)) ||
		    smlm_device_value_refused(candidate.entry, b->parameters) !=
		    SMLM_NONE || !pads_stand(load, candidate.entry->kind,
		    b->parameters) ||
		    !smlm_device_ends(candidate.entry, b->end)) {
			refuse(refusal, SMLM_RULE_BINDING_REFUSED, board,
			    candidate.entry, NULL);
			return (false);
		}
		use = use_of(load, i, &candidate, &at, &holder);
		if (use != FREE) {
			refuse(refusal, rules[use], board, at, &holder);
			return (false);
		}
	}
	return (true);
}

/* Whether policy lets the app's requests name the entry of number device. */
static bool
may_name(const smlm_policy_t *policy, uint32_t device)
{
	if (policy->entry_count == SMLM_EVERY_ENTRY)
		return (true);
#ifdef SMLM_BOUND_SEED_NAMES_ANY_ENTRY
	/* Seeded fault: a request is looked up in the whole table. */
	return (true);
#endif
	for (uint32_t i = 0; i < policy->entry_count; i++)
		if (policy->entries[i] == device)
			return (true);
	return (false);
}

/* The entry of kind that has the name of so many bytes, or NULL. */
static const smlm_device_t *
entry_named(const smlm_board_t *board, const smlm_kind_t *kind,
    const char *name, uint32_t bytes)
{
	const uint32_t entries = board == NULL ? 0 : board->device_count;

	/* A name stands once with one kind. */
	for (uint32_t i = 0; i < entries; i++)
		if (board->devices[i].kind == kind &&
		    same_name(name, bytes, board->devices[i].name))
			return (&board->devices[i]);
	return (NULL);
}

/*
 * The first of the rules on a pad by itself that pad breaks as the one of
 * parameter, or SMLM_RULE_NONE: it admits the end that it is left at, and where
 * the driver reads it, the board lists it as an input too, which a request, asked,
 * must be able to name, and which admits the pull.  *at is then the entry at
 * fault, or NULL for an input that the board does not have.
 */
static uint32_t
pad_breaks(const smlm_binding_load_t *load, const smlm_parameter_t *parameter,
    const smlm_device_t *pad, bool asked, const smlm_device_t **at)
{
	const smlm_board_t *board = board_of(load);
	const smlm_device_t *input;

	*at = pad;
#ifndef SMLM_BOUND_SEED_PAD_AT_ANY_END
	/* Seeded fault: without this, a pad is left as its board forbids. */
	if (!smlm_device_ends(pad, parameter->pad_end))
		return (SMLM_RULE_REQUESTED_PAD_END_REFUSED);
#endif
	if (parameter->input == NULL)
		return (SMLM_RULE_NONE);
	input = entry_named(board, parameter->input, pad->name,
	    smlm_name_bytes(pad->name));
	*at = input;
#ifdef SMLM_BOUND_SEED_PAD_BY_ITS_OUTPUT
	/* Seeded fault: the entry as an output says that a pad can be read. */
	if (input == NULL)
		return (SMLM_RULE_NONE);
#endif
#ifdef SMLM_BOUND_SEED_INPUT_OF_ANY_ENTRY
	/* Seeded fault: the input is found among all of the board's. */
	asked = false;
#endif
	if (input == NULL || (asked &&
	    !may_name(load->policy, (uint32_t)(input - board->devices))))
		return (SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT);
#ifndef SMLM_BOUND_SEED_PAD_WITH_ANY_PULL
	/* Seeded fault: without this, a pull that the board defeats is taken. */
	if (parameter->pull < input->admits[0].least ||
	    parameter->pull > input->admits[0].greatest)
		return (SMLM_RULE_REQUESTED_PAD_PULL_REFUSED);
#endif
	return (SMLM_RULE_NONE);
}

/*
 * Whether each pad that values of a device of kind name by its place is an entry
 * of the board that can be one, whatever the app's requests may name, or is left
 * out where it may be.
 */
static bool
pads_stand(const smlm_binding_load_t *load, const smlm_kind_t *kind,
    const int64_t values[])
{
	const smlm_board_t *board = board_of(load);
	const smlm_parameter_t *parameter;
	const smlm_device_t *pad, *at;

	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		parameter = &kind->parameters[i];
		if (parameter->sort != SMLM_SORT_PAD ||
		    (parameter->optional != 0 && values[i] == SMLM_NONE))
			continue;
		pad = pad_at(board, kind, values, i);
		if (pad == NULL)
			return (false);
#ifdef SMLM_BOUND_SEED_PAD_OF_ANY_KIND
		/* Seeded fault: policy makes a pad of whatever it names. */
		continue;
#endif
		if (pad->kind != parameter->pad ||
		    pad_breaks(load, parameter, pad, false, &at) !=
		    SMLM_RULE_NONE)
			return (false);
	}
	return (true);
}

/*
 * The entry of name, of kind, that a request of the load may name, or NULL with
 * *refusal complete by rule: its entry is then one that the board has and the app
 * may not name.
 */
static const smlm_device_t *
asked_entry(const smlm_binding_load_t *load, const smlm_kind_t *kind,
    const smlm_name_t *name, uint32_t rule, smlm_device_refusal_t *refusal)
{
	const smlm_board_t *board = board_of(load);
	const smlm_device_t *entry = entry_named(board, kind, name->untrusted,
	    name->bytes);

	if (entry != NULL &&
	    may_name(load->policy, (uint32_t)(entry - board->devices)))
		return (entry);
	refuse(refusal, rule, board, entry, NULL);
	return (NULL);
}

bool
smlm_binding_names(const smlm_binding_t *binding, const smlm_ask_t *ask)
{
	uint32_t at;

#ifndef SMLM_BOUND_SEED_ANY_OWNER
	/* Seeded fault: without this, it is of every need of its name. */
	if (binding->owner != ask->owner)
		return (false);
#endif
	/* A zero byte inside the need's name never matches. */
	for (at = 0; at < ask->field_bytes; at++)
		if (binding->field[at] == '\0' ||
		    (uint8_t)binding->field[at] != ask->field[at])
			return (false);
	return (binding->field[at] == '\0');
}

/* What policy binds to the need asked, or NULL. */
static const smlm_binding_t *
binding_of(const smlm_policy_t *policy, const smlm_ask_t *ask)
{
	for (uint32_t i = 0; i < policy->binding_count; i++)
		if (smlm_binding_names(&policy->bindings[i], ask))
			return (&policy->bindings[i]);
	return (NULL);
}

/*
 * Makes row, which has its entry, its values, its end policy and its binding, the
 * load's next: that of the need asked, at place of the entry.
 */
static void
take_row(smlm_binding_load_t *load, const smlm_ask_t *ask, uint32_t place,
    smlm_held_t *row)
{
	const smlm_device_t *entry = row->entry;

	*row = (smlm_held_t){
		.entry = entry,
#ifndef SMLM_BOUND_SEED_STATE_APART
		.state = entry->state,
#else
		/* Seeded fault: a place's state lies behind the entry's. */
		.state = (uint8_t *)entry->state + place,
#endif
		.ready = entry->ready == NULL ? NULL : &entry->ready[place],
		.field = ask->field,
		.end = row->end,
		.field_bytes = (uint8_t)(ask->field_bytes <= SMLM_NAME_BYTES_MAX ?
		    ask->field_bytes : SMLM_NAME_BYTES_MAX + 1),
		.binding = row->binding,
		.app = app_of(load),
		.policy = row->binding != 0,
#ifdef SMLM_BOUND_SEED_SIZE_OF_IMAGE
		.asked = row->binding == 0 ? ask->values : NULL,
#endif
	};
	if (load->last == NULL)
		load->first = row;
	else
		load->last->after = row;
	load->last = row;
}

/* Binds the need asked by b, which stands already and is not judged again. */
static bool
bind_by_policy(smlm_binding_load_t *load, const smlm_ask_t *ask,
    const smlm_binding_t *b, smlm_device_refusal_t *refusal)
{
	const smlm_board_t *board = board_of(load);
	const uint32_t before = (uint32_t)(b - load->policy->bindings);
	/* Without the rows of this load, which its requests came to later. */
	const smlm_binding_load_t first = { .engine = load->engine,
	    .policy = load->policy };
	const smlm_device_t *entry = &board->devices[b->device];
	smlm_held_t *row;
	int64_t *values;

	if (entry->kind != ask->kind) {
		refuse(refusal, SMLM_RULE_BINDING_OF_ANOTHER_KIND, board,
		    entry, NULL);
		return (false);
	}
#ifndef SMLM_BOUND_SEED_BINDING_SERVES_TWO
	/*
	 * Two needs have one name only in an image that has changed since it was
	 * judged.  Seeded fault: without this, both are of one place.
	 */
	for (row = load->first; row != NULL; row = row->after)
		if (row->binding == before + 1) {
			refuse(refusal, SMLM_RULE_BINDING_WITHOUT_NEED, board,
			    entry, NULL);
			return (false);
		}
#endif
	row = lend_row(load, entry, refusal);
	if (row == NULL)
		return (false);
	row->end = (uint8_t)b->end;
	row->binding = before + 1;
	values = (void *)(row + 1);
	for (uint32_t i = 0; i < ask->kind->parameter_count; i++)
		values[i] = b->parameters[i];
	if (!lend_strings(load, entry, values, refusal))
		return (false);
	/*
	 * The host may have changed them since.  A length bounds a copy, and a
	 * driver takes a pad for one of the table.  That each pad has one holder, and
	 * a whole one configuration, rests on the host's leaving the policy as it was
	 * judged.
	 */
	if (smlm_device_value_refused(entry, values) != SMLM_NONE ||
	    !pads_stand(load, ask->kind, values)) {
		refuse(refusal, SMLM_RULE_BINDING_REFUSED, board, entry, NULL);
		return (false);
	}
	copy_strings(ask->kind, values, b->strings);
	take_row(load, ask, places_taken(&first, before, entry), row);
	return (true);
}

/*
 * The value at index of a request: a signed number of 64 bits; or, where the kind
 * has a string or a pad there, the length of the string or of the pad's name.  No
 * entry admits what a request states of the other form: a number in the place of a
 * string, -1 here, or a string in a number's, which is past 32 bits.
 */
static int64_t
value_at(const smlm_ask_t *ask, uint32_t index)
{
	const uint8_t *at = ask->values +
	    (size_t)index * SMLM_IMAGE_REQUEST_VALUE_SIZE;
	const uint32_t low = smlm_load_le(at + SMLM_IMAGE_REQUEST_VALUE_LOW_OFFSET,
	    SMLM_IMAGE_REQUEST_VALUE_LOW_SIZE);
	const uint32_t high = smlm_load_le(at +
	    SMLM_IMAGE_REQUEST_VALUE_HIGH_OFFSET, SMLM_IMAGE_REQUEST_VALUE_HIGH_SIZE);

	if (ask->kind->parameters[index].sort != SMLM_SORT_NUMBER)
		return (high == SMLM_IMAGE_STRING_VALUE ? (int64_t)low : -1);
	return ((int64_t)((uint64_t)high << 32 | low));
}

/* Whether bytes at name are a name that an entry can have. */
static bool
pad_name_whole(const uint8_t *name, uint32_t bytes)
{
	if (bytes == 0 || bytes > SMLM_NAME_BYTES_MAX)
		return (false);
	for (uint32_t i = 0; i < bytes; i++) {
#ifdef SMLM_BOUND_SEED_ANY_PAD_NAME
		/* Seeded fault: a name of any bytes is looked up. */
		break;
#endif
		if (name[i] < SMLM_IMAGE_LEAST_NAME_BYTE ||
		    name[i] > SMLM_IMAGE_GREATEST_NAME_BYTE)
			return (false);
	}
	return (true);
}

/*
 * Whether a request that states a name of so many bytes for the pad of parameter
 * leaves the pad out, as the kind lets it.
 */
static bool
leaves_out(const smlm_parameter_t *parameter, uint32_t bytes)
{
#ifdef SMLM_BOUND_SEED_ANY_PAD_LEFT_OUT
	/* Seeded fault: the image says which pads may be left out. */
	return (parameter != NULL && bytes == 0);
#endif
	return (parameter->optional != 0 && bytes == 0);
}

/*
 * Judges values, which were read from a request for a device of entry, and copies
 * the strings of it behind them, whose room is that of the lengths among them.
 * The name of a pad is judged and not copied, and the pad's value is still the
 * length of its name, in whose place find_pads() puts the pad.  Returns the first
 * parameter that the entry does not admit, or SMLM_NONE.  The lengths are held to
 * the bytes that the request has, since the image may have changed.
 */
static uint32_t
asked_values(const smlm_ask_t *ask, const smlm_device_t *entry,
    int64_t values[])
{
	const smlm_kind_t *kind = ask->kind;
	uint8_t *to = (uint8_t *)&values[kind->parameter_count];
	const uint8_t *from = ask->strings;
	uint32_t left = ask->strings_bytes, bytes, value;

	value = smlm_device_value_refused(entry, values);
	if (value != SMLM_NONE)
		return (value);
	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		if (kind->parameters[i].sort == SMLM_SORT_NUMBER)
			continue;
		bytes = (uint32_t)values[i];
		if (bytes > left)
			return (i);
		if (kind->parameters[i].sort == SMLM_SORT_PAD) {
			if (!leaves_out(&kind->parameters[i], bytes) &&
			    !pad_name_whole(from, bytes))
				return (i);
		} else {
			for (uint32_t j = 0; j < bytes; j++)
				*to++ = from[j];
		}
		from += bytes;
		left -= bytes;
	}
	return (SMLM_NONE);
}

/*
 * Replaces the length of each pad's name in values by the place of the entry that
 * has the name, or by SMLM_NONE for a pad that the request leaves out, or returns
 * false with *refusal complete.  The lengths were held to the bytes of the request
 * as they were copied to values.  A name is judged again once it is copied, since
 * the image may have changed.
 */
static bool
find_pads(const smlm_binding_load_t *load, const smlm_ask_t *ask,
    const smlm_device_t *entry, int64_t values[], smlm_device_refusal_t *refusal)
{
	const smlm_kind_t *kind = ask->kind;
	const uint8_t *from = ask->strings;
	const smlm_device_t *pad;
	smlm_name_t name;
	uint32_t bytes;

	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		if (kind->parameters[i].sort == SMLM_SORT_NUMBER)
			continue;
		bytes = (uint32_t)values[i];
		if (kind->parameters[i].sort == SMLM_SORT_PAD &&
		    leaves_out(&kind->parameters[i], bytes)) {
#ifndef SMLM_BOUND_SEED_NO_PAD_IS_THE_FIRST
			values[i] = SMLM_NONE;
#else
			/* Seeded fault: a pad left out is the table's first entry. */
			values[i] = 0;
#endif
		} else if (kind->parameters[i].sort == SMLM_SORT_PAD) {
			copy_name(&name, from, bytes);
			if (!pad_name_whole((const uint8_t *)name.untrusted,
			    name.bytes)) {
				refusal->value = i;
				refuse(refusal, SMLM_RULE_REQUESTED_VALUE_REFUSED,
				    board_of(load), entry, NULL);
				return (false);
			}
			pad = asked_entry(load, kind->parameters[i].pad, &name,
			    SMLM_RULE_REQUESTED_PAD_FINDS_NO_ENTRY, refusal);
			if (pad == NULL) {
				refusal->asked = name;
				refusal->value = i;
				return (false);
			}
			values[i] = pad - board_of(load)->devices;
		}
		from += bytes;
	}
	return (true);
}

/*
 * Whether no pad of a request, by its place in the board's table, breaks a rule by
 * itself; else false with *refusal complete by the first of the rules that one
 * breaks, and of the pads that break it the first.
 */
static bool
pads_admitted(const smlm_binding_load_t *load, const smlm_kind_t *kind,
    const int64_t values[], smlm_device_refusal_t *refusal)
{
	const smlm_board_t *board = board_of(load);
	const smlm_device_t *pad, *at, *fault = NULL;
	uint32_t rule, first = SMLM_RULE_COUNT;

	for (uint32_t i = 0; i < kind->parameter_count; i++) {
		pad = pad_at(board, kind, values, i);
		if (pad == NULL)
			continue;
		rule = pad_breaks(load, &kind->parameters[i], pad, true, &at);
		/* The rules are numbered in the order in which they are judged. */
		if (rule == SMLM_RULE_NONE || rule >= first)
			continue;
		first = rule;
		fault = at;
		refusal->value = i;
	}
	if (first == SMLM_RULE_COUNT)
		return (true);
	if (first == SMLM_RULE_REQUESTED_PAD_FINDS_NO_INPUT) {
		pad = &board->devices[values[refusal->value]];
		copy_name(&refusal->asked, (const uint8_t *)pad->name,
		    smlm_name_bytes(pad->name));
	}
	refuse(refusal, first, board, fault, NULL);
	return (false);
}

/*
 * Binds the need asked to entry, by its request, each of whose values is read
 * once, into the row.
 */
static bool
bind_to_entry(smlm_binding_load_t *load, const smlm_ask_t *ask,
    const smlm_device_t *entry, smlm_device_refusal_t *refusal)
{
	static const uint32_t rules[] = {
		[FIRMWARE_UNIT] = SMLM_RULE_FIRMWARE_UNIT_REQUESTED,
		[PIN_IN_USE] = SMLM_RULE_REQUESTED_PIN_IN_USE,
		[PLACES_TAKEN] = SMLM_RULE_REQUESTED_PLACES_TAKEN,
		[IDENTITY_IN_USE] = SMLM_RULE_REQUESTED_IDENTITY_IN_USE,
		[WHOLE_HAS_OTHER_VALUES] =
		    SMLM_RULE_REQUESTED_WHOLE_HAS_OTHER_VALUES,
	};
	const smlm_board_t *board = board_of(load);
	const uint32_t bindings =
#ifndef SMLM_BOUND_SEED_POLICY_COMES_LATER
	    load->policy->binding_count;
#else
	    /* Seeded fault: a request is not held against policy's bindings. */
	    0;
#endif
	const smlm_kind_t *kind = ask->kind;
	bound_t candidate = { .entry = entry,
	    .field = ask->field, .field_bytes = ask->field_bytes,
	    .holder = SMLM_HOLDER_THIS_APP, .need = refusal->need,
	    .setting = ask->owner == SMLM_OWNER_APP };
	const smlm_device_t *at;
	smlm_held_t *row;
	int64_t *values;
	uint32_t value;
	bound_t holder;
	use_t use;

	row = lend_row(load, entry, refusal);
	if (row == NULL)
		return (false);
	values = (void *)(row + 1);
	for (uint32_t i = 0; i < kind->parameter_count && i < ask->value_count;
	    i++)
		values[i] = value_at(ask, i);
	if (!lend_strings(load, entry, values, refusal))
		return (false);
#ifndef SMLM_BOUND_SEED_COUNT_OF_IMAGE
	if (ask->value_count != kind->parameter_count) {
		refusal->value = SMLM_NONE;
		refuse(refusal, SMLM_RULE_REQUESTED_VALUE_REFUSED, board, entry,
		    NULL);
		return (false);
	}
#else
	/* Seeded fault: the image says how many values there are. */
	for (uint32_t i = ask->value_count; i < kind->parameter_count; i++)
		values[i] = kind->parameters[i].least;
#endif
	candidate.parameters = values;
	candidate.strings = (const uint8_t *)&values[kind->parameter_count];
	value = asked_values(ask, entry, values);
	if (value != SMLM_NONE) {
		refusal->value = value;
		refuse(refusal, SMLM_RULE_REQUESTED_VALUE_REFUSED, board, entry,
		    NULL);
		return (false);
	}
	if (!find_pads(load, ask, entry, values, refusal))
		return (false);
	if (!smlm_device_ends(entry, ask->end)) {
		refuse(refusal, SMLM_RULE_REQUESTED_END_REFUSED, board, entry, NULL);
		return (false);
	}
	if (!pads_admitted(load, kind, values, refusal))
		return (false);
	use = use_of(load, bindings, &candidate, &at, &holder);
	if (use != FREE) {
		refuse(refusal, rules[use], board, at, &holder);
		return (false);
	}
	row->end = (uint8_t)ask->end;
	take_row(load, ask, places_taken(load, bindings, entry), row);
	return (true);
}

/* Binds the need asked by its request. */
static bool
bind_by_request(smlm_binding_load_t *load, const smlm_ask_t *ask,
    smlm_device_refusal_t *refusal)
{
	const smlm_device_t *entry;

	copy_name(&refusal->asked, ask->name, ask->name_bytes);
	entry = asked_entry(load, ask->kind, &refusal->asked,
	    SMLM_RULE_REQUEST_FINDS_NO_ENTRY, refusal);
	return (entry != NULL && bind_to_entry(load, ask, entry, refusal));
}

bool
smlm_need_binds(smlm_binding_load_t *load, const smlm_ask_t *ask,
    smlm_device_refusal_t *refusal)
{
	const smlm_binding_t *binding = binding_of(load->policy, ask);

	*refusal = (smlm_device_refusal_t){ .need = rows_before(load, NULL),
	    .setting = ask->owner == SMLM_OWNER_APP };
	copy_name(&refusal->field, ask->field, ask->field_bytes);
	if (binding != NULL)
		return (bind_by_policy(load, ask, binding, refusal));
	if (ask->has_request)
		return (bind_by_request(load, ask, refusal));
	refuse(refusal, SMLM_RULE_NEED_UNBOUND, board_of(load), NULL, NULL);
	return (false);
}

void
smlm_need_refused(const smlm_ask_t *ask, uint32_t need, uint32_t rule,
    smlm_device_refusal_t *refusal)
{
	*refusal = (smlm_device_refusal_t){ .need = need,
	    .setting = ask->owner == SMLM_OWNER_APP };
	copy_name(&refusal->field, ask->field, ask->field_bytes);
	refuse(refusal, rule, NULL, NULL, NULL);
}

/*
 * The row behind row in the record as it is with the load, the first one for
 * NULL, or NULL behind the last.
 */
static const smlm_held_t *
next_row(const smlm_binding_load_t *load, const smlm_held_t *row)
{
	const smlm_held_t *next = row == NULL ?
	    smlm_engine_bound(load->engine)->first : row->after;

	if (next != NULL || (row != NULL && row->app == app_of(load)))
		return (next);
	return (load->first);
}

/* The row of the device in force at index, below the count of them. */
static const smlm_held_t *
row_in_force(const in_force_t *of, uint32_t index)
{
	const smlm_held_t *row = next_row(of->load, NULL);

	while (row->entry->unit != of->unit || index-- != 0)
		row = next_row(of->load, row);
	return (row);
}

static uint32_t
count_in_force(const in_force_t *of)
{
	uint32_t count = 0;

	for (const smlm_held_t *row = next_row(of->load, NULL); row != NULL;
	    row = next_row(of->load, row))
		count += row->entry->unit == of->unit;
	return (count);
}

/* What a check of a unit reads its bindings by. */
static void
binding_in_force(const void *of, uint32_t index, smlm_unit_binding_t *out)
{
	const smlm_held_t *held = row_in_force(of, index);

	*out = (smlm_unit_binding_t){ .entry = held->entry,
	    .parameters = held->entry->kind->parameter_count == 0 ? NULL :
	    smlm_held_values(held),
	    .strings = smlm_held_strings(held), .end = held->end,
	    .app = held->app, .policy = held->policy,
	    .setting = smlm_held_setting(held) };
}

/* Says in *refusal that rule refuses the load, by the need that held is of. */
static void
refuse_row(const smlm_binding_load_t *load, const smlm_held_t *held,
    uint32_t rule, smlm_device_refusal_t *refusal)
{
	uint32_t count;

	*refusal = (smlm_device_refusal_t){ .need = rows_before(load, held),
	    .setting = smlm_held_setting(held),
	    .kind = (uint32_t)(held->entry->kind -
	    smlm_engine_kinds(load->engine, &count)) };
	copy_name(&refusal->field, held->field, held->field_bytes);
	refuse(refusal, rule, board_of(load), held->entry, NULL);
}

bool
smlm_units_fit(const smlm_binding_load_t *load, smlm_device_refusal_t *refusal)
{
	const smlm_board_t *board = board_of(load);
	const uint32_t units = board == NULL ? 0 : board->unit_count;
	in_force_t of = { .load = load };
	smlm_unit_bindings_t bindings = { .at = binding_in_force, .of = &of };
	const smlm_held_t *held, *last;
	uint32_t answer, index;

	for (of.unit = 0; of.unit < units; of.unit++) {
		bindings.count = count_in_force(&of);
		if (board->units[of.unit].check == NULL || bindings.count == 0)
			continue;
		/*
		 * The rows of the load are the last ones, if it has any here.
		 */
		last = row_in_force(&of, bindings.count - 1);
		if (last->app != app_of(load))
			continue;
		index = bindings.count - 1;
		answer = board->units[of.unit].check(&bindings, &index);
		if (answer == 0)
			continue;
		/*
		 * One that names no binding of the load is taken for the last.
		 */
		held = index < bindings.count ? row_in_force(&of, index) : last;
		if (held->app != app_of(load))
			held = last;
		refuse_row(load, held, SMLM_RULE_UNIT_CHECK_REFUSED, refusal);
		refusal->check = answer;
		return (false);
	}
	return (true);
}

void
smlm_storage_refused(const smlm_binding_load_t *load,
    smlm_device_refusal_t *refusal)
{
	const smlm_held_t *largest = NULL;
	size_t most = 0, bytes;

	for (const smlm_held_t *row = load->first; row != NULL;
	    row = row->after) {
		bytes = smlm_place_bytes(row->entry, smlm_held_values(row));
		if (bytes > most) {
			most = bytes;
			largest = row;
		}
	}
	if (largest == NULL)
		return;
	refuse_row(load, largest, SMLM_RULE_STORAGE_FINDS_NO_ROOM, refusal);
	refusal->bytes = most < UINT32_MAX ? (uint32_t)most : UINT32_MAX;
}

void
smlm_binding_refused(const smlm_binding_load_t *load, uint32_t binding,
    uint32_t rule, smlm_device_refusal_t *refusal)
{
	const smlm_binding_t *b = &load->policy->bindings[binding];
	const smlm_board_t *board = board_of(load);

	*refusal = (smlm_device_refusal_t){ .need = binding,
	    .setting = b->owner == SMLM_OWNER_APP };
	copy_name(&refusal->field, (const uint8_t *)b->field,
	    smlm_name_bytes(b->field));
	refuse(refusal, rule, board, &board->devices[b->device], NULL);
}

void
smlm_bound_commit(const smlm_binding_load_t *load)
{
	smlm_bound_t *bound = smlm_engine_bound(load->engine);

	if (load->first == NULL)
		return;
	if (bound->last == NULL)
		bound->first = load->first;
	else
		bound->last->after = load->first;
	bound->last = load->last;
}

bool
smlm_bound_device(const smlm_bound_t *bound, uint32_t app, uint32_t device,
    smlm_device_health_t *out)
{
	uint32_t before = 0;

	for (const smlm_held_t *row = bound->first; row != NULL; row = row->after) {
		if (row->app != app || smlm_held_setting(row))
			continue;
		if (before == device) {
			out->entry = row->entry;
			out->parameters = row->entry->kind->parameter_count == 0 ?
			    NULL : smlm_held_values(row);
			copy_name(&out->field, row->field, row->field_bytes);
			return (true);
		}
		before++;
	}
	return (false);
}
