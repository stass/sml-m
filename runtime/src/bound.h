/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What is bound: the engine's one record of the devices that its apps hold, and
 * the decision which device a need gets.
 *
 * A need is bound by policy's binding of it or else by the request in the image,
 * if policy lets the app ask for the entry.  Whatever a load is about to bind is
 * compared with the record: the units that the firmware uses itself, the rows of
 * the apps loaded before, every binding of the policy at hand, and what the
 * requests of this load have taken so far.  A pin has one unit, an entry no more
 * holders than places, and no two devices of one unit agree on their identity.
 * Where the devices of a unit must fit together, the board's check of the unit
 * judges them once every need of the load has its device.
 *
 * No table counts the rows that there could be.  A row lies in the blocks of its
 * app: the engine's funnel lends a load the room of each, in the order of the
 * needs, as soon as the need's entry is known, and what a request states is read
 * there once and judged there.  The rows count from smlm_bound_commit() on, when
 * the funnel has kept them, so a load that is refused has taken nothing, and
 * nothing takes a row back later: a slot's devices stay its own for the engine's
 * life.
 */

#ifndef SMLM_BOUND_H
#define SMLM_BOUND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlmicro.h"

/*
 * A device that a process slot holds, or a setting: a place of an entry, with
 * what it is configured with and the need that it is bound to.  Behind it lie its
 * values, one for each parameter of its kind (smlm_held_values()), and behind
 * those the bytes of the ones that are strings, one after another at the lengths
 * that the binding states.  The rows of a process follow one another in the order
 * of the words that name them.  No process holds a setting, so nothing but the
 * configuration and the giving up of the engine reaches its row.
 *
 * The driver's bytes and room in lent are reached through this row alone, by
 * the loan descriptor or the writer record of the scope, so it stays as it is
 * while that is open: the opening of a second scope on the device faults,
 * whatever the driver answers.
 */
typedef struct smlm_held smlm_held_t;

struct smlm_held {
	/*
	 * The engine's, in the first row of a process: while the process has
	 * ended and owes resets, the first row of the one that owes them next.
	 */
	alignas(SMLM_ARENA_ALIGN) smlm_held_t	*next;
	/* The row behind it in the record or, while a load decides, in the load. */
	smlm_held_t		*after;
	const smlm_device_t	*entry;
	/* What a function of the device is handed: the storage, if it has any. */
	void			*state;
	smlm_ready_t		*ready;		/* null: never signals */
	const uint8_t		*field;		/* or key; the image's */
	/* What the driver lent at the scope's opening; stale without one. */
	smlm_lent_t		 lent;
#ifdef SMLM_PEERS_SEED_LENT_COPIED
	/* The seeded fault: the engine copies what is lent. */
	uint8_t			 copy[16];
#endif
#ifdef SMLM_BOUND_SEED_SIZE_OF_IMAGE
	/* The seeded fault: the image's values, null for policy's. */
	const uint8_t		*asked;
#endif
	uint32_t		 app;		/* by its number */
	union {
		/*
		 * While the load decides: one more than the place of the
		 * policy's binding that bound it, or 0 for a request.
		 */
		uint32_t	 binding;
		/* Once a process has it: the slot of that in the app. */
		uint32_t	 process;
	};
	/* One more than the registration slot of its watch, or 0. */
	uint16_t		 watch;
	uint8_t			 end;
	/* How many rows its process has from this one on; 0 for a setting. */
	uint8_t			 devices;
	uint8_t			 field_bytes;	/* past the greatest: longer */
	bool			 policy;	/* bound by it, by no request */
	bool			 owed;		/* a delivery, to its watch */
};

static_assert(sizeof(smlm_held_t) % SMLM_ARENA_ALIGN == 0 &&
    alignof(int64_t) <= SMLM_ARENA_ALIGN, "the values lie behind their row");

/* The values of held, one for each parameter of its kind. */
static inline const int64_t *
smlm_held_values(const smlm_held_t *held)
{
	return ((const void *)(held + 1));
}

/* Whether held, whose load has bound its needs, is a setting. */
static inline bool
smlm_held_setting(const smlm_held_t *held)
{
	return (held->devices == 0);
}

/* The record: its rows, first to last, each naming the one behind it. */
typedef struct smlm_bound {
	const smlm_board_t	*board;		/* null without one */
	smlm_held_t		*first;		/* null without a row */
	smlm_held_t		*last;
} smlm_bound_t;

/*
 * A load's part of the record of its engine: the rows that its needs have
 * taken, first to last, in room that the engine's funnel lent, and the policy
 * that it is decided by.
 */
typedef struct smlm_binding_load {
	smlm_engine_t		*engine;
	const smlm_policy_t	*policy;
	smlm_held_t		*first;
	smlm_held_t		*last;
} smlm_binding_load_t;

/*
 * A need as the decision takes it: the kind that it states, its owner, a class
 * or SMLM_OWNER_APP, and its field or key, and its request, if has_request: the
 * end policy, value_count values of SMLM_IMAGE_REQUEST_VALUE_SIZE bytes each,
 * the name and the strings_bytes bytes of the values that are strings.  The
 * bytes are the image's, and no decision rests on an earlier read of one: a
 * value is judged as it is copied from here.
 */
typedef struct smlm_ask {
	const smlm_kind_t	*kind;
	const uint8_t		*field;
	const uint8_t		*values;
	const uint8_t		*name;
	const uint8_t		*strings;
	uint32_t		 owner;
	uint32_t		 field_bytes;
	uint32_t		 value_count;
	uint32_t		 name_bytes;
	uint32_t		 strings_bytes;
	uint32_t		 end;
	bool			 has_request;
} smlm_ask_t;

/*
 * The bytes that binding a device takes of an app's blocks, a multiple of
 * SMLM_ARENA_ALIGN: its row, with the values and with the strings among them at
 * the lengths that they state, and the storage of its place.  A function of the
 * entry and the values alone, which entry admits, so a host that sizes an arena
 * asks it too.
 */
size_t	smlm_binding_bytes(const smlm_device_t *entry, const int64_t values[]);

/* Of these the bytes of the place's storage, 0 where the entry states none. */
size_t	smlm_place_bytes(const smlm_device_t *entry, const int64_t values[]);

/* What the rows of the load take together. */
size_t	smlm_rows_bytes(const smlm_binding_load_t *load);

/*
 * Whether the storage of the places of the load, all of whose needs are bound,
 * has a size together, and then that in *bytes.  It is made from the values that
 * the rows hold.
 */
bool	smlm_places_size(const smlm_binding_load_t *load, size_t *bytes);

/*
 * Gives each row of the load whose place has storage its own, one after another in
 * the order of the needs, of the smlm_places_size() bytes from storage up to end.
 */
void	smlm_places_store(smlm_binding_load_t *load, uint8_t *storage,
	    const uint8_t *end);

/*
 * Whether the bindings of the load's policy stand by themselves, beside what is
 * bound: each names an entry that admits its values and its end policy, and none
 * takes what the firmware, a loaded app or a binding before it has.  False with
 * *refusal the first that does not, its need being the binding's place.
 */
bool	smlm_policy_stands(const smlm_binding_load_t *load,
	    smlm_device_refusal_t *refusal);

/*
 * Decides the load's next need and gives it the next row, or returns false with
 * *refusal saying why.
 */
bool	smlm_need_binds(smlm_binding_load_t *load, const smlm_ask_t *ask,
	    smlm_device_refusal_t *refusal);

/*
 * Whether every check of a unit that the load has a device of passes, over the
 * devices of the unit that count and those of the load; else false with
 * *refusal saying which need the check found at fault.
 */
bool	smlm_units_fit(const smlm_binding_load_t *load,
	    smlm_device_refusal_t *refusal);

/* The bytes of the strings of held, or null where its kind has none. */
const uint8_t	*smlm_held_strings(const smlm_held_t *held);

/*
 * Says in *refusal that the need that ask states, by its number, breaks rule,
 * by itself and for no entry.
 */
void	smlm_need_refused(const smlm_ask_t *ask, uint32_t need, uint32_t rule,
	    smlm_device_refusal_t *refusal);

/* Whether binding is of the need that ask states. */
bool	smlm_binding_names(const smlm_binding_t *binding, const smlm_ask_t *ask);

/*
 * Says in *refusal that the app finds no room, by the device of the load whose
 * storage takes the most, the first of those that take as much.  Leaves *refusal as
 * it is where no device of the load has storage.
 */
void	smlm_storage_refused(const smlm_binding_load_t *load,
	    smlm_device_refusal_t *refusal);

/* Says in *refusal that a binding of the policy, by its place, breaks rule. */
void	smlm_binding_refused(const smlm_binding_load_t *load, uint32_t binding,
	    uint32_t rule, smlm_device_refusal_t *refusal);

/* Makes the rows of the load count, whose room the engine has kept. */
void	smlm_bound_commit(const smlm_binding_load_t *load);

/* What smlm_health_device() answers of the record, for the app by its number from 0. */
bool	smlm_bound_device(const smlm_bound_t *bound, uint32_t app, uint32_t device,
	    smlm_device_health_t *out);

#endif /* !SMLM_BOUND_H */
