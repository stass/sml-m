/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "store_range.h"

#include <stddef.h>

#include "smlmicro.h"

/* The one of the two buffers that the sequence does not lie in. */
static smlm_store_slot_t *
spare(smlm_store_t *store)
{
	return (store->sequence.slot == &store->slots[0] ? &store->slots[1] :
	    &store->slots[0]);
}

static uint32_t
unit_after(uint32_t unit)
{
	return ((unit + 1) % SMLM_STORE_UNITS);
}

void
smlm_store_begin(smlm_store_t *store, smlm_store_value_t *values,
    uint32_t count, uint32_t hz, uint32_t pace_ms)
{
	/* Member by member: a whole store made first would take its size of stack. */
	store->sequence = (smlm_store_sequence_t){ .slot = NULL };
	store->made = (smlm_store_sequence_t){ .slot = NULL };
	store->values = values;
	store->count = count;
	store->unit = SMLM_STORE_UNITS - 1;
	store->next = SMLM_STORE_SLOTS;
	store->looked = 0;
	store->state = SMLM_STORE_READING;
	store->out = SMLM_RANGE_NOTHING;
	store->times = smlm_store_times_begin(hz, pace_ms);
#ifndef SMLM_STORE_SEED_READ_WITHOUT_VALUES
	if (count == 0)
		store->state = SMLM_STORE_SAVING;
#else
	/* Seeded fault: a program that keeps nothing has the range read. */
#endif
}

static void
hand_out(smlm_store_t *store)
{
	for (uint32_t i = 0; i < store->count; i++)
		smlm_store_hand(&store->sequence, &store->values[i]);
}

/*
 * Whether found, which lies behind every slot that was read before, is newer than the
 * newest of those.  Where none was whole their turn is 0, and no turn is less.
 */
static bool
is_newer(const smlm_store_t *store, const smlm_store_sequence_t *found)
{
#if defined(SMLM_STORE_SEED_FIRST_FOUND)
	/* Seeded fault: the first whole slot counts. */
	return (store->sequence.slot == NULL);
#elif defined(SMLM_STORE_SEED_PLACE_IGNORED)
	/* Seeded fault: of equal turns the first counts. */
	return (store->sequence.slot == NULL ||
	    found->turn > store->sequence.turn);
#elif defined(SMLM_STORE_SEED_PLACE_BEFORE_TURN)
	/* Seeded fault: within a unit the later slot counts, whatever its turn. */
	if (store->sequence.slot != NULL &&
	    store->unit == store->looked / SMLM_STORE_SLOTS)
		return (true);
#endif
	return (found->turn >= store->sequence.turn);
}

/* The slot that was read lies in the spare buffer. */
static void
look_at_slot(smlm_store_t *store)
{
	smlm_store_sequence_t found;

	if (smlm_store_read(spare(store), &found) && is_newer(store, &found)) {
		store->sequence = found;
		store->unit = store->looked / SMLM_STORE_SLOTS;
#ifdef SMLM_STORE_SEED_FOUND_SLOT_WRITTEN
		/* Seeded fault: a start goes on in the unit that it finds. */
		store->next = store->looked % SMLM_STORE_SLOTS + 1;
#endif
	}
}

static void
read_ended(smlm_store_t *store, bool succeeded)
{
#ifndef SMLM_STORE_SEED_UNREAD_IS_EMPTY
	if (!succeeded) {
		store->state = SMLM_STORE_UNREAD;
#ifdef SMLM_STORE_SEED_UNREAD_HANDED
		/* Seeded fault: what was read before the refusal is handed out. */
		hand_out(store);
#endif
		return;
	}
	look_at_slot(store);
#else
	/* Seeded fault: a slot that could not be read is one that holds nothing. */
	if (succeeded)
		look_at_slot(store);
#endif
	store->looked++;
	if (store->looked < SMLM_STORE_UNITS * SMLM_STORE_SLOTS)
		return;

	store->state = SMLM_STORE_SAVING;
	hand_out(store);
#ifdef SMLM_STORE_SEED_START_SAVES
	/* Seeded fault: a start saves what it has read. */
	smlm_store_times_changed(&store->times, 0);
#endif
}

static void
erase_ended(smlm_store_t *store, bool succeeded)
{
#if defined(SMLM_STORE_SEED_ERASE_BY_READING)
	/* Seeded fault: a refused erase is taken as done. */
	succeeded = true;
#elif defined(SMLM_STORE_SEED_SWITCH_AGAIN)
	/* Seeded fault: behind a refused erase the next change tries again. */
	if (!succeeded) {
		store->times.owed = false;
		return;
	}
#endif
	if (!succeeded) {
		store->state = SMLM_STORE_ENDED;
		return;
	}
	store->unit = unit_after(store->unit);
	store->next = 0;
}

static void
write_ended(smlm_store_t *store, bool succeeded)
{
#ifdef SMLM_STORE_SEED_SAVING_GOES_ON
	/* Seeded fault: behind a refused write the next change tries the next unit. */
	if (!succeeded) {
		store->next = SMLM_STORE_SLOTS;
		return;
	}
#endif
	if (!succeeded) {
		store->state = SMLM_STORE_ENDED;
		return;
	}
	store->next++;
#ifndef SMLM_STORE_SEED_DROPPED_RETURNS
	store->sequence = store->made;
#else
	/* Seeded fault: what a save had no room for is still there for the next. */
	store->sequence.turn = store->made.turn;
#endif
}

void
smlm_store_ended(smlm_store_t *store, bool succeeded)
{
	const smlm_range_work_t ended = store->out;

	store->out = SMLM_RANGE_NOTHING;
	switch (ended) {
	case SMLM_RANGE_NOTHING:
		break;
	case SMLM_RANGE_READ:
		read_ended(store, succeeded);
		break;
	case SMLM_RANGE_ERASE:
		erase_ended(store, succeeded);
		break;
	case SMLM_RANGE_WRITE:
		write_ended(store, succeeded);
		break;
	}
}

static bool
has_next_turn(const smlm_store_t *store)
{
#ifdef SMLM_STORE_SEED_TURN_WRAPS
	/* Seeded fault: the turn behind the greatest is the least. */
	if (store->sequence.turn == SMLM_STORE_GREATEST_TURN)
		return (true);
#endif
	return (store->sequence.turn < SMLM_STORE_GREATEST_TURN);
}

static uint32_t
next_turn(const smlm_store_t *store)
{
#ifdef SMLM_STORE_SEED_TURN_REUSED
	/* Seeded fault: every save of a start has one turn. */
	if (store->made.slot != NULL)
		return (store->made.turn);
#endif
	return (store->sequence.turn + 1);
}

static smlm_range_op_t
read_next_slot(smlm_store_t *store)
{
	return ((smlm_range_op_t){
		.work = SMLM_RANGE_READ,
		.unit = store->looked / SMLM_STORE_SLOTS,
		.slot = store->looked % SMLM_STORE_SLOTS,
		.to = spare(store)->bytes,
	});
}

/*
 * The save that is owed: its write where the newest's unit has a slot that this start
 * erased, and first an erase where it has none.  The write holds the values as they now
 * stand, so a later change owes the next save, and it alone is charged to the allowance.
 */
static smlm_range_op_t
save(smlm_store_t *store, uint64_t now)
{
	if (store->next == SMLM_STORE_SLOTS)
		return ((smlm_range_op_t){
			.work = SMLM_RANGE_ERASE,
#ifndef SMLM_STORE_SEED_HEAD_ERASED
			.unit = unit_after(store->unit),
#else
			/* Seeded fault: the newest snapshot's own unit is erased. */
			.unit = store->unit,
#endif
		});

	store->made = smlm_store_make(spare(store), &store->sequence,
	    store->values, store->count, next_turn(store));
	smlm_store_times_write(&store->times, now);
	return ((smlm_range_op_t){
		.work = SMLM_RANGE_WRITE,
		.unit = store->unit,
		.slot = store->next,
		.from = store->made.slot->bytes,
	});
}

uint64_t
smlm_store_wake(const smlm_store_t *store)
{
	if (store->out != SMLM_RANGE_NOTHING)
		return (SMLM_NEVER);
	switch (store->state) {
	case SMLM_STORE_READING:
		return (0);
	case SMLM_STORE_SAVING:
		return (smlm_store_times_due(&store->times));
	case SMLM_STORE_UNREAD:
	case SMLM_STORE_ENDED:
		break;
	}
	return (SMLM_NEVER);
}

smlm_range_op_t
smlm_store_next(smlm_store_t *store, uint64_t now)
{
	smlm_range_op_t op = { .work = SMLM_RANGE_NOTHING };

	if (now < smlm_store_wake(store))
		return (op);

	if (store->state == SMLM_STORE_READING)
		op = read_next_slot(store);
	else if (has_next_turn(store))
		op = save(store, now);
	else
		store->state = SMLM_STORE_ENDED;
	store->out = op.work;
	return (op);
}

smlm_store_set_t
smlm_store_change(smlm_store_t *store, uint32_t i, const uint8_t *bytes,
    uint32_t length, uint64_t now)
{
	const smlm_store_set_t set = smlm_store_set(&store->values[i], bytes,
	    length);

	if (set == SMLM_STORE_SET_CHANGED)
		smlm_store_times_changed(&store->times, now);
	return (set);
}
