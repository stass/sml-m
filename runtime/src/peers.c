/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Messages between the processes of an app, and the timers and reply targets of
 * each: peers.h.
 */

#include <stdbool.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>

#include "admission.h"
#include "chance.h"
#include "codec.h"
#include "mailbox.h"
#include "message_decode.h"
#include "object.h"
#include "peers.h"
#include "period.h"
#include "registrations.h"
#include "scheduler.h"
#include "smlm_image.h"
#include "smlm_isa.h"
#include "smlm_sched.h"
#include "spawns.h"
#include "ticks.h"
#include "walk_units.h"

static_assert(SMLM_ISA_ORIGIN_WORDS == 3, "the origin is three words");

#ifdef SMLM_PEERS_SEED_ROOM_RESERVED
enum { RESERVED = 4 };	/* words */
#endif

/* The records of a ring that a unit of a cleanup takes out. */
#if defined(SMLM_PEERS_SEED_RING_STAYS)
/* Seeded fault: none, and the messages stay for the next process. */
#define	RECORDS_OF_A_UNIT	0u
#elif defined(SMLM_PEERS_SEED_RING_AT_ONCE)
/* Seeded fault: one unit empties the ring, however long. */
#define	RECORDS_OF_A_UNIT	UINT32_MAX
#else
#define	RECORDS_OF_A_UNIT	((uint32_t)SMLM_SCHED_CLEANUP_RECORDS)
#endif
#define	WATCHES_OF_A_UNIT	((uint32_t)SMLM_SCHED_CLEANUP_WATCHES)
#define	CLEARING_WORDS		((uint32_t)SMLM_SCHED_CLEARING_WORDS)

static smlm_inbox_t	*inbox_of(const smlm_process_slot_t *s,
    uint32_t descriptor);
static smlm_enrollment_t	enroll(const smlm_peers_t *peers,
    const smlm_process_slot_t *s, const uint8_t *record, uint32_t bytes,
    uint32_t *at);
static smlm_enrollment_t	enroll_step(const smlm_peers_t *peers,
    uint32_t slot, smlm_objects_t *objects, uint32_t pc, uint32_t descriptor,
    const uint32_t *message, smlm_registration_kind_t kind,
    smlm_held_t *device, uint32_t *at);
static smlm_enrollment_t	enroll_watch(const smlm_peers_t *peers,
    const smlm_process_slot_t *s, smlm_held_t *device,
    const uint8_t *record, uint32_t bytes, uint32_t *at);
static smlm_enrollment_t	enroll_monitor(const smlm_peers_t *peers,
    const smlm_process_slot_t *s, const uint8_t *record, uint32_t bytes,
    uint32_t *at);
static uint32_t	owed_of_its_own(const smlm_process_slot_t *s);
static uint32_t	watched_units(const smlm_peers_t *peers);
static void	tell_watchers(const smlm_peers_t *peers, uint32_t slot,
    uint32_t unit);
static uint32_t	slot_past(const smlm_peers_t *peers, uint32_t count,
    size_t ends, uint32_t number);
static void	rest_watches(const smlm_peers_t *peers);
static void	unlink_source(const smlm_peers_t *peers,
    const smlm_process_slot_t *s, uint32_t registration);
static uint32_t	owner_of(const smlm_peers_t *peers, uint32_t word,
    uint32_t *registration);
static bool	answer(const smlm_peers_t *peers, const uint32_t *at,
    const uint8_t *record, uint32_t bytes);
static void	write_origin(const smlm_firing_t *firing, uint32_t *to);
static uint32_t	first_timer(const smlm_process_slot_t *s);
static void	settle_restart(const smlm_peers_t *peers, uint32_t slot);
static bool	end_wait(const smlm_peers_t *peers, uint32_t slot);
static uint64_t	fire_timer(const smlm_peers_t *peers, smlm_inbox_t *inbox,
    uint32_t registration, uint64_t due);

void
smlm_peers_self(const smlm_peers_t *peers, uint32_t slot, uint32_t *to)
{
	to[0] = peers != NULL ? slot : 0;
	to[1] = peers != NULL ? peers->slots[slot].generation : 0;
}

uint32_t
smlm_peers_chance(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_process_slot_t *s;

	if (peers == NULL)
		return (0);
	s = &peers->slots[slot];
#ifdef SMLM_PEERS_SEED_DRAWS_SHARED
	/* Seeded fault: a process moves what another of its app draws. */
	return (smlm_chance_draw(peers->chance, peers->app, slot,
	    s->generation, peers->slots[0].draws++));
#elif defined(SMLM_PEERS_SEED_DRAWS_BY_SLOT)
	/* Seeded fault: every process of a slot draws the same row. */
	return (smlm_chance_draw(peers->chance, peers->app, slot, 0,
	    s->draws++));
#else
	return (smlm_chance_draw(peers->chance, peers->app, slot,
	    s->generation, s->draws++));
#endif
}

void
smlm_peers_whereis(const smlm_peers_t *peers, uint32_t service, uint32_t *to)
{
	const smlm_process_slot_t *s = smlm_peer_of_service(peers, service);

	to[0] = s != NULL;
	to[1] = s != NULL ? (uint32_t)(s - peers->slots) : 0;
	to[2] = s != NULL ? s->generation : 0;
}

/* The end of a walk that packs a message and was pending at place, or NULL. */
static void
end_walk(smlm_objects_t *objects, const smlm_message_place_t *place)
{
	if (place != NULL)
		smlm_message_walk_end(objects);
}

/* The end of a send whose walk was pending at place, or NULL. */
static smlm_sending_t
send_ends(smlm_objects_t *objects, const smlm_message_place_t *place,
    smlm_sending_t how)
{
	end_walk(objects, place);
	return (how);
}

/*
 * Copies the finished record into the ring of the process in to and wakes it,
 * or finds no room: the outcome of the send.
 */
static smlm_isa_send_outcome_t
commit(const smlm_peers_t *peers, const smlm_process_slot_t *to,
    const uint8_t *record, uint32_t bytes)
{
#ifdef SMLM_PEERS_SEED_PUBLISHED_EARLY
	/* Seeded fault: the record is published without its last byte. */
	bytes = bytes > 0 ? bytes - 1 : 0;
#endif
	if (!smlm_mailbox_append(&to->inbox->mailbox, record, bytes,
	    (uint16_t)peers->app, *peers->clock))
#ifndef SMLM_PEERS_SEED_OUTCOMES_EXCHANGED
		return (SMLM_ISA_SEND_OUTCOME_FULL);
#else
		/* Seeded fault: a full ring and no process change places. */
		return (SMLM_ISA_SEND_OUTCOME_CLOSED);
#endif
#ifndef SMLM_PEERS_SEED_NO_WAKE
	/* Seeded fault: without this, a process that waits never runs again. */
	(void)smlm_sched_wake(peers->sched, peers->app,
	    (uint32_t)(to - peers->slots));
#endif
	return (SMLM_ISA_SEND_OUTCOME_SENT);
}

/* The units of the commit of a record of bytes bytes. */
static uint32_t
commit_units(uint32_t bytes)
{
	return (SMLM_ISA_WALK_COMMIT + smlm_walk_copy_units(bytes));
}

/*
 * A step of the walk that packs the message at message into record, pending at
 * place or, where that is NULL, not begun, with its place in walk after it.
 * SMLM_PACKED with the record's bytes in *bytes once the step can also pay for
 * the commit; until then a finished record goes on as an unfinished one does.
 */
static smlm_packing_t
pack_step(const smlm_objects_t *objects, uint32_t descriptor,
    const uint32_t *message, uint8_t *record, const smlm_message_place_t *place,
    smlm_message_walk_t *walk, uint32_t *bytes)
{
	smlm_packing_t packing;

	walk->units = SMLM_ISA_WALK_UNITS;
	/* What is sent stays in the app, so the one limit is the app's. */
	packing = place != NULL ?
	    smlm_message_pack_next(walk, objects, descriptor, place) :
	    smlm_message_pack_first(walk, objects, descriptor, message,
	    SMLM_IMAGE_GREATEST_MESSAGE_LIMIT, record);
	if (packing != SMLM_PACKED)
		return (packing);
	*bytes = (uint32_t)(walk->place.to - record);
	return (walk->units < commit_units(*bytes) ? SMLM_PACKING_GOES_ON :
	    SMLM_PACKED);
}

/*
 * The seeded faults of a send of several steps, each in its first:
 * SMLM_PEERS_SEED_FOUND_ONCE keeps the receiver found there for the others,
 * SMLM_PEERS_SEED_ROOM_RESERVED takes room of its ring that the commit gives
 * back, SMLM_PEERS_SEED_FULL_FIRST answers full where the ring has no room for
 * another record of what is packed, and SMLM_PEERS_SEED_PUBLISHED_FIRST puts
 * that into the ring.
 */
smlm_sending_t
smlm_peers_send(const smlm_peers_t *peers, const smlm_process_slot_t *to,
    smlm_objects_t *objects, uint32_t pc, uint32_t descriptor,
    const uint32_t *message, uint32_t *outcome)
{
	const smlm_owner_t owner = { .kind = SMLM_PENDING_MESSAGE, .pc = pc };
	const smlm_message_place_t *place;
	uint8_t *record;
	smlm_message_walk_t walk;
	uint32_t bytes;

#ifdef SMLM_PEERS_SEED_FOUND_ONCE
	static const smlm_process_slot_t *found;

	(void)smlm_objects_packing_room(objects, owner, &place);
	if (place == NULL)
		found = to;
	to = found;
#endif
	if (to == NULL) {
#ifndef SMLM_PEERS_SEED_OUTCOMES_EXCHANGED
		*outcome = SMLM_ISA_SEND_OUTCOME_CLOSED;
#else
		*outcome = SMLM_ISA_SEND_OUTCOME_FULL;
#endif
		/* A process that is alone may have no object memory. */
		if (objects != NULL)
			smlm_message_walk_end(objects);
		return (SMLM_SENDING_DONE);
	}
	record = smlm_objects_packing_room(objects, owner, &place);
	/* Not reached: no send begins while an operation is pending. */
	if (record == NULL)
		__builtin_trap();
	if (inbox_of(to, descriptor) == NULL)
		return (send_ends(objects, place, SMLM_SENDING_BAD_MESSAGE));
	switch (pack_step(objects, descriptor, message, record, place, &walk,
	    &bytes)) {
	case SMLM_PACKED:
#ifdef SMLM_PEERS_SEED_ROOM_RESERVED
		if (place != NULL)
			to->inbox->mailbox.area += RESERVED;
#endif
		*outcome = commit(peers, to, record, bytes);
		return (send_ends(objects, place, SMLM_SENDING_DONE));
	case SMLM_PACKING_GOES_ON:
		break;
	case SMLM_PACKING_BAD_MESSAGE:
		return (send_ends(objects, place, SMLM_SENDING_BAD_MESSAGE));
	case SMLM_PACKING_TOO_LARGE:
		*outcome = SMLM_ISA_SEND_OUTCOME_TOO_LARGE;
		return (send_ends(objects, place, SMLM_SENDING_DONE));
	}
#ifdef SMLM_PEERS_SEED_ROOM_RESERVED
	if (place == NULL)
		to->inbox->mailbox.area -= RESERVED;
#endif
#ifdef SMLM_PEERS_SEED_FULL_FIRST
	if (place == NULL && to->inbox->mailbox.messages > 0) {
		*outcome = SMLM_ISA_SEND_OUTCOME_FULL;
		return (SMLM_SENDING_DONE);
	}
#endif
#ifdef SMLM_PEERS_SEED_PUBLISHED_FIRST
	if (place == NULL)
		(void)commit(peers, to, record,
		    (uint32_t)(walk.place.to - record));
#endif
	smlm_message_walk_keep(objects, owner, &walk.place);
	return (SMLM_SENDING_GOES_ON);
}

bool
smlm_peers_pending(const smlm_peers_t *peers, uint32_t slot,
    uint32_t descriptor)
{
	const smlm_inbox_t *inbox = peers == NULL ? NULL :
	    inbox_of(&peers->slots[slot], descriptor);
	smlm_mailbox_head_t head;
	smlm_firing_t firing;

	if (inbox == NULL)
		return (false);
	switch (smlm_mailbox_head(&inbox->mailbox, &head)) {
	case SMLM_MAILBOX_EMPTY:
		break;
	case SMLM_MAILBOX_MESSAGE:
		return (true);
	case SMLM_MAILBOX_MARKER:
		return (smlm_registrations_firing(&inbox->registrations,
		    head.slot, &firing));
	}
	return (false);
}

/*
 * Answers the spawn whose class word is at at that no process began, for the
 * reason outcome.
 */
static smlm_spawning_t
spawns_none(smlm_isa_spawn_outcome_t outcome, uint32_t *at)
{
	at[0] = outcome;
	at[1] = 0;
	at[2] = 0;
	return (SMLM_SPAWNING_DONE);
}

/*
 * Begins the process of slot to, which a spawn took and which is empty, with the
 * packed argument of bytes bytes at record in its ring, and writes its address.
 */
static smlm_spawning_t
begin_spawned(const smlm_peers_t *peers, uint32_t to, const uint8_t *record,
    uint32_t bytes, uint32_t *at)
{
#ifndef SMLM_PEERS_SEED_ARGUMENT_LEFT_OUT
	/*
	 * Not refused: the ring is empty, and the load judged that it holds the
	 * class's largest argument.
	 */
	if (!smlm_mailbox_append(&peers->slots[to].inbox->mailbox, record, bytes,
	    (uint16_t)peers->app, *peers->clock))
		__builtin_trap();
#else
	/* Seeded fault: the new process finds an argument of zeros. */
	static const uint8_t zeros[SMLM_IMAGE_GREATEST_MESSAGE_LIMIT];

	(void)record;
	(void)smlm_mailbox_append(&peers->slots[to].inbox->mailbox, zeros, bytes,
	    (uint16_t)peers->app, *peers->clock);
#endif
	if (!smlm_sched_reach(peers->sched, peers->app, to))
		__builtin_trap();
	smlm_peers_begin(peers, to);
	at[0] = SMLM_ISA_SPAWN_OUTCOME_STARTED;
	at[1] = to;
	at[2] = peers->slots[to].generation;
	return (SMLM_SPAWNING_DONE);
}

smlm_spawning_t
smlm_peers_spawn(const smlm_peers_t *peers, uint32_t slot,
    smlm_objects_t *objects, uint32_t pc, uint32_t descriptor,
    const uint32_t *message, uint32_t *at)
{
	const smlm_owner_t owner = { .kind = SMLM_PENDING_MESSAGE, .pc = pc };
	const smlm_spawned_t *c = peers == NULL ? NULL :
	    smlm_spawns_class(&peers->spawns, at[0]);
	const smlm_message_place_t *place;
	smlm_message_walk_t walk;
	smlm_process_slot_t *s;
	uint32_t bytes, to;
	uint8_t *record;

#ifndef SMLM_PEERS_SEED_ANY_ARGUMENT
	/* Seeded fault: without this, a process decodes what is no argument of its. */
	if (c != NULL && c->descriptor != descriptor)
		c = NULL;
#endif
	if (c == NULL)
		return (SMLM_SPAWNING_BAD_MESSAGE);
#ifdef SMLM_PEERS_SEED_SLOT_BEFORE_SIZE
	/* Seeded fault: no slot is answered for an argument that is too large. */
	to = smlm_spawns_take(&peers->spawns, c);
	if (to == SMLM_SPAWNS_NO_SLOT)
		return (spawns_none(SMLM_ISA_SPAWN_OUTCOME_NO_SLOT, at));
	smlm_spawns_open(&peers->spawns, c, to);
#endif
	s = &peers->slots[slot];
	record = smlm_objects_packing_room(objects, owner, &place);
	/* Not reached: no spawn begins while an operation is pending. */
	if (record == NULL)
		__builtin_trap();
#ifdef SMLM_PEERS_SEED_LOOKS_ANEW
	/* Seeded fault: a spawn that waits takes another slot that is lower. */
	if (s->taken != 0) {
		smlm_spawns_open(&peers->spawns, c, s->taken - 1);
		s->taken = smlm_spawns_take(&peers->spawns, c) + 1;
	}
#endif
	if (s->taken != 0) {
		/* The walk is over, and its record ends at its place. */
		to = s->taken - 1;
		bytes = (uint32_t)(place->to - record);
	} else {
		switch (pack_step(objects, descriptor, message, record, place,
		    &walk, &bytes)) {
		case SMLM_PACKED:
			break;
		case SMLM_PACKING_GOES_ON:
			smlm_message_walk_keep(objects, owner, &walk.place);
			return (SMLM_SPAWNING_GOES_ON);
		case SMLM_PACKING_BAD_MESSAGE:
			end_walk(objects, place);
			return (SMLM_SPAWNING_BAD_MESSAGE);
		case SMLM_PACKING_TOO_LARGE:
			end_walk(objects, place);
			return (spawns_none(SMLM_ISA_SPAWN_OUTCOME_TOO_LARGE, at));
		}
		to = smlm_spawns_take(&peers->spawns, c);
#ifdef SMLM_PEERS_SEED_NO_SLOT_IN_CLEANUP
		/* Seeded fault: a slot whose cleanup is not done is none. */
		if (to != SMLM_SPAWNS_NO_SLOT && peers->slots[to].cleanup != 0) {
			smlm_spawns_open(&peers->spawns, c, to);
			to = SMLM_SPAWNS_NO_SLOT;
		}
#endif
		if (to == SMLM_SPAWNS_NO_SLOT) {
#ifdef SMLM_PEERS_SEED_REFUSED_IN_RING
			/* Seeded fault: a process of the class finds the argument. */
			(void)smlm_mailbox_append(&peers->slots[c->first].inbox->
			    mailbox, record, bytes, (uint16_t)peers->app,
			    *peers->clock);
#endif
			end_walk(objects, place);
			return (spawns_none(SMLM_ISA_SPAWN_OUTCOME_NO_SLOT, at));
		}
		if (peers->slots[to].cleanup != 0) {
			s->taken = to + 1;
			smlm_message_walk_keep(objects, owner, &walk.place);
		}
	}
	if (peers->slots[to].cleanup != 0)
		return (SMLM_SPAWNING_GIVES_UP);
	s->taken = 0;
#ifndef SMLM_PEERS_SEED_PACKED_STAYS
	/* Seeded fault: without this, the next spawn sends this one's argument. */
	end_walk(objects, place);
#endif
	return (begin_spawned(peers, to, record, bytes, at));
}

bool
smlm_peers_spawn_waits(const smlm_peers_t *peers, uint32_t slot)
{
	const uint32_t taken = peers == NULL ? 0 : peers->slots[slot].taken;

	return (taken != 0 && peers->slots[taken - 1].cleanup != 0);
}

/*
 * A step of the decode of record by the receive of owner, pending at place or,
 * where that is NULL, not begun, into slots; TAKEN once its objects exist.
 */
static smlm_receipt_t
decode_step(smlm_objects_t *objects, smlm_owner_t owner,
    const smlm_decode_place_t *place, smlm_receive_space_t space,
    uint32_t descriptor, const smlm_record_t *record, uint32_t *slots)
{
	const smlm_space_kind_t into = space == SMLM_RECEIVE_HEAP ?
	    SMLM_SPACE_HEAP : SMLM_SPACE_SCRATCH;
	smlm_receipt_t receipt = SMLM_RECEIPT_BAD_MESSAGE;
	smlm_decode_walk_t walk;

	walk.units = SMLM_ISA_WALK_UNITS;
	switch (place != NULL ?
	    smlm_message_decode_next(&walk, objects, into, descriptor, record,
	    place) :
	    smlm_message_decode_first(&walk, objects, into, descriptor, record,
	    slots)) {
	case SMLM_DECODED:
		receipt = SMLM_RECEIPT_TAKEN;
		break;
	case SMLM_DECODING_GOES_ON:
		smlm_decode_walk_keep(objects, owner, &walk.place);
		return (SMLM_RECEIPT_GOES_ON);
	case SMLM_DECODING_BUSY:
		receipt = SMLM_RECEIPT_BUILD_OPEN;
		break;
	case SMLM_DECODING_NO_ROOM:
		receipt = SMLM_RECEIPT_NO_ROOM;
		break;
	case SMLM_DECODING_BAD_RECORD:
		/*
		 * Not reached: the walk of a send sized each.  The fault ends
		 * the process, whose slots nothing may read any more.
		 */
		break;
	}
	if (place != NULL)
		smlm_message_walk_end(objects);
	return (receipt);
}

/*
 * The seeded faults of a receive of several steps:
 * SMLM_PEERS_SEED_REMOVED_FIRST takes the record out of the ring in the first,
 * and SMLM_PEERS_SEED_TAKES_ONE_FIRING hands over the first firing alone.
 */
smlm_receipt_t
smlm_peers_receive(const smlm_peers_t *peers, uint32_t slot,
    smlm_objects_t *objects, uint32_t pc, smlm_receive_space_t space,
    uint32_t descriptor, uint32_t *to)
{
	const smlm_owner_t owner = { .kind = SMLM_PENDING_RECEIVE, .pc = pc };
	smlm_inbox_t *inbox = peers == NULL ? NULL :
	    inbox_of(&peers->slots[slot], descriptor);
	const smlm_decode_place_t *place;
	smlm_message_figures_t figures;
	smlm_mailbox_head_t head;
	smlm_firing_t firing;
	smlm_receipt_t receipt;
	bool fired = false;

	if (inbox == NULL || !smlm_code_message(smlm_objects_code(objects),
	    descriptor, &figures))
		return (SMLM_RECEIPT_BAD_MESSAGE);
	/* One that a receive has begun to decode stays at the head. */
	switch (smlm_mailbox_head(&inbox->mailbox, &head)) {
	case SMLM_MAILBOX_EMPTY:
		return (SMLM_RECEIPT_WAITING);
	case SMLM_MAILBOX_MESSAGE:
		break;
	case SMLM_MAILBOX_MARKER:
		if (!smlm_registrations_firing(&inbox->registrations,
		    head.slot, &firing)) {
#ifdef SMLM_PEERS_SEED_DEAD_WAITS
			/* Seeded fault: what stands behind it is not looked at. */
			return (SMLM_RECEIPT_WAITING);
#endif
			smlm_registrations_take(&inbox->registrations,
			    &inbox->mailbox, head.slot);
			return (SMLM_RECEIPT_REMOVED);
		}
		head.record = firing.record;
		fired = true;
		break;
	}
	if (figures.words > 0 && smlm_build_open(objects))
		return (SMLM_RECEIPT_BUILD_OPEN);
	/* The room of the scratch does not show whether a region is open. */
	if (space == SMLM_RECEIVE_NO_REGION)
		return (SMLM_RECEIPT_NO_ROOM);
	place = smlm_decode_walk_place(objects, owner);
	receipt = decode_step(objects, owner, place, space, descriptor,
	    &head.record, to);
#ifdef SMLM_PEERS_SEED_REMOVED_FIRST
	if (receipt == SMLM_RECEIPT_GOES_ON && place == NULL && !fired)
		smlm_mailbox_remove(&inbox->mailbox);
#endif
	if (receipt != SMLM_RECEIPT_TAKEN)
		return (receipt);
#ifdef SMLM_PEERS_SEED_ORIGIN_OVER_MESSAGE
	/* Seeded fault: the origin starts at the message's last slot. */
	figures.slots--;
#endif
#ifdef SMLM_PEERS_SEED_TAKES_ONE_FIRING
	if (place != NULL)
		firing.missed = 0;
#endif
	if (fired) {
		write_origin(&firing, &to[figures.slots]);
		smlm_registrations_take(&inbox->registrations, &inbox->mailbox,
		    head.slot);
		return (SMLM_RECEIPT_TAKEN);
	}
	/* The origin of a message of the app's own: the app, and no route. */
	to[figures.slots] = SMLM_ISA_ORIGIN_KIND_PEER;
	to[figures.slots + 1] = head.sender;
#ifdef SMLM_PEERS_SEED_NO_SENDER
	/* Seeded fault: every message says that the first app sent it. */
	to[figures.slots + 1] = 0;
#endif
	to[figures.slots + 2] = 0;
	smlm_mailbox_remove(&inbox->mailbox);
	return (SMLM_RECEIPT_TAKEN);
}

smlm_receipt_t
smlm_peers_take_argument(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_process_slot_t *s = &peers->slots[slot];
	const smlm_owner_t owner = { .kind = SMLM_PENDING_RECEIVE,
	    .pc = smlm_process_pc(s->process).raw };
	smlm_mailbox_head_t head;
	smlm_receipt_t receipt;

	/* The argument was in the ring before any other record could be. */
	if (smlm_mailbox_head(&s->inbox->mailbox, &head) != SMLM_MAILBOX_MESSAGE)
		__builtin_trap();
	receipt = decode_step(s->objects, owner,
	    smlm_decode_walk_place(s->objects, owner), SMLM_RECEIVE_HEAP,
	    peers->spawns.classes[s->class_index].descriptor, &head.record,
	    smlm_process_entry_frame(s->process));
#ifdef SMLM_PEERS_SEED_BEGINS_WITHOUT_ROOM
	/* Seeded fault: a process runs though its heap did not hold the argument. */
	if (receipt == SMLM_RECEIPT_NO_ROOM)
		receipt = SMLM_RECEIPT_TAKEN;
#endif
	if (receipt == SMLM_RECEIPT_TAKEN) {
		smlm_mailbox_remove(&s->inbox->mailbox);
		s->starting = SMLM_STARTING_CLEARED;
	}
	return (receipt);
}

/* Writes the origin of what a registration delivers to the three words at to. */
static void
write_origin(const smlm_firing_t *firing, uint32_t *to)
{
	switch (firing->kind) {
	case SMLM_REGISTRATION_TARGET:
		to[0] = SMLM_ISA_ORIGIN_KIND_REPLY;
		to[1] = firing->token;
		to[2] = 0;
		return;
	case SMLM_REGISTRATION_WATCH:
		to[0] = SMLM_ISA_ORIGIN_KIND_DEVICE;
		to[1] = firing->token;
		to[2] = 0;
		return;
	case SMLM_REGISTRATION_MONITOR:
		to[0] = SMLM_ISA_ORIGIN_KIND_MONITOR;
		to[1] = firing->ended;
		to[2] = firing->token;
		return;
	case SMLM_REGISTRATION_TIMER:
		break;
	}
	to[0] = SMLM_ISA_ORIGIN_KIND_TIMER;
#ifndef SMLM_PEERS_SEED_ORIGIN_PARTS_EXCHANGED
	to[1] = firing->missed;
	to[2] = firing->token;
#else
	to[1] = firing->token;
	to[2] = firing->missed;
#endif
}

smlm_receipt_t
smlm_peers_receive_by(const smlm_peers_t *peers, uint32_t slot,
    smlm_objects_t *objects, uint32_t pc, uint32_t descriptor, uint32_t *at)
{
	smlm_message_figures_t figures;
	smlm_receipt_t receipt;
	uint64_t deadline;
	uint32_t token;

	receipt = smlm_peers_receive(peers, slot, objects, pc,
	    SMLM_RECEIVE_HEAP, descriptor, &at[1]);
	if (receipt == SMLM_RECEIPT_TAKEN)
		at[0] = 1;
#ifndef SMLM_PEERS_SEED_TAKEN_STAYS_ARMED
	/*
	 * A record ends the wait, whenever it is whole.  Seeded fault: without
	 * this, a later wait is woken by this one's deadline.
	 */
	if (receipt == SMLM_RECEIPT_TAKEN || receipt == SMLM_RECEIPT_GOES_ON)
		smlm_peers_remove_deadline(peers, slot);
#endif
	if (receipt != SMLM_RECEIPT_WAITING)
		return (receipt);
	/* Nothing is written yet, so the deadline is still there. */
	deadline = at[0] | (uint64_t)at[1] << 32;
#ifndef SMLM_PEERS_SEED_ARMED_WHEN_PAST
	if (*peers->clock < deadline) {
#else
	/* Seeded fault: a receive waits at its deadline too. */
	if (*peers->clock <= deadline) {
#endif
		smlm_peers_arm_deadline(peers, slot, deadline);
		return (receipt);
	}
	token = at[2];
	/* Not reached: the receive found the descriptor. */
	if (!smlm_code_message(smlm_objects_code(objects), descriptor,
	    &figures))
		__builtin_trap();
	__builtin_memset(at, 0, (1 + figures.slots + SMLM_ISA_ORIGIN_WORDS) *
	    sizeof(at[0]));
#ifdef SMLM_PEERS_SEED_OUTCOME_UNWRITTEN
	/* Seeded fault: the outcome's slot keeps the deadline's low word. */
	at[0] = (uint32_t)deadline;
#endif
	smlm_peers_remove_deadline(peers, slot);
#ifndef SMLM_PEERS_SEED_TIMEOUT_LEAVES_TARGET
	/* Seeded fault: without this, a reply after the timeout is accepted. */
	smlm_registrations_close(&peers->slots[slot].inbox->registrations,
	    token);
#else
	(void)token;
#endif
	return (SMLM_RECEIPT_TIMED_OUT);
}

smlm_enrollment_t
smlm_peers_timer(const smlm_peers_t *peers, uint32_t slot,
    smlm_objects_t *objects, uint32_t pc, uint32_t descriptor,
    const uint32_t *message, uint32_t *at)
{
	return (enroll_step(peers, slot, objects, pc, descriptor, message,
	    SMLM_REGISTRATION_TIMER, NULL, at));
}

smlm_enrollment_t
smlm_peers_monitor(const smlm_peers_t *peers, uint32_t slot,
    smlm_objects_t *objects, uint32_t pc, uint32_t descriptor,
    const uint32_t *message, uint32_t *at)
{
	return (enroll_step(peers, slot, objects, pc, descriptor, message,
	    SMLM_REGISTRATION_MONITOR, NULL, at));
}

smlm_enrollment_t
smlm_peers_watch(const smlm_peers_t *peers, uint32_t slot,
    smlm_objects_t *objects, uint32_t pc, uint32_t descriptor,
    const uint32_t *message, uint32_t *at)
{
	smlm_held_t *device = smlm_peer_device(peers, slot, at[0]);

#ifdef SMLM_PEERS_SEED_WATCH_IN_TABLE
	/* Seeded fault: the word is looked up in the engine's record. */
	device = peers->watches->bound->first;
	for (uint32_t i = 0; device != NULL && i < at[0]; i++)
		device = device->after;
#endif
	if (device == NULL)
		return (SMLM_ENROLLING_NO_DEVICE);
	return (enroll_step(peers, slot, objects, pc, descriptor, message,
	    SMLM_REGISTRATION_WATCH, device, at));
}

/*
 * A step of the walk of a registration's message, whose last one registers what
 * kind says: a timer, a monitor or the watch of device, NULL for the others.
 */
static smlm_enrollment_t
enroll_step(const smlm_peers_t *peers, uint32_t slot, smlm_objects_t *objects,
    uint32_t pc, uint32_t descriptor, const uint32_t *message,
    smlm_registration_kind_t kind, smlm_held_t *device, uint32_t *at)
{
	const smlm_owner_t owner = { .kind = SMLM_PENDING_MESSAGE, .pc = pc };
	const smlm_process_slot_t *s = peers == NULL ? NULL :
	    &peers->slots[slot];
	const smlm_message_place_t *place;
	smlm_enrollment_t how = SMLM_ENROLLING_BAD_MESSAGE;
	smlm_message_walk_t walk;
	uint8_t *record;
	uint32_t bytes;

	/* The descriptor of a walk that is under way has passed. */
	if (s == NULL || inbox_of(s, descriptor) == NULL)
		return (how);
	record = smlm_objects_packing_room(objects, owner, &place);
	/* Not reached: no registration begins while an operation is pending. */
	if (record == NULL)
		__builtin_trap();
	switch (pack_step(objects, descriptor, message, record, place, &walk,
	    &bytes)) {
	case SMLM_PACKED:
		if (kind == SMLM_REGISTRATION_WATCH)
			how = enroll_watch(peers, s, device, record, bytes, at);
		else if (kind == SMLM_REGISTRATION_MONITOR)
			how = enroll_monitor(peers, s, record, bytes, at);
		else
			how = enroll(peers, s, record, bytes, at);
		break;
	case SMLM_PACKING_GOES_ON:
		smlm_message_walk_keep(objects, owner, &walk.place);
		return (SMLM_ENROLLING_GOES_ON);
	case SMLM_PACKING_BAD_MESSAGE:
		break;
	case SMLM_PACKING_TOO_LARGE:
		how = SMLM_ENROLLING_QUOTA;
		break;
	}
	if (place != NULL)
		smlm_message_walk_end(objects);
	return (how);
}

/*
 * Registers a timer of the process in s with the finished record, whose
 * duration and repetition are at at, where its token goes; or finds no slot.
 */
static smlm_enrollment_t
enroll(const smlm_peers_t *peers, const smlm_process_slot_t *s,
    const uint8_t *record, uint32_t bytes, uint32_t *at)
{
	smlm_registrations_t *r = &s->inbox->registrations;
	uint8_t *to = smlm_registrations_offer(r, bytes);
	uint64_t ticks;
	uint32_t registration;

	if (to == NULL)
		return (SMLM_ENROLLING_QUOTA);
	__builtin_memcpy(to, record, bytes);
	ticks = smlm_ticks(at[0] | (uint64_t)at[1] << 32, peers->tick_hz);
	/* A due time is later than the clock, so only an observation meets it. */
	if (ticks == 0)
		ticks = 1;
	registration = smlm_registrations_open(r, bytes, at[2] != 0 ? ticks : 0);
	smlm_peers_set_timer(peers, first_timer(s) + registration,
	    smlm_instant(*peers->clock, ticks));
	at[0] = smlm_registrations_token(r, registration);
	return (SMLM_ENROLLED);
}

/*
 * Sets the watch of device, one of the process in s, with the finished record,
 * and fires it, since what the device had to tell may have come before; at at
 * goes its token.  Or finds no slot.
 */
static smlm_enrollment_t
enroll_watch(const smlm_peers_t *peers, const smlm_process_slot_t *s,
    smlm_held_t *device, const uint8_t *record, uint32_t bytes,
    uint32_t *at)
{
	smlm_registrations_t *r = &s->inbox->registrations;
	const uint32_t registration = smlm_registrations_watch(r,
	    device->watch != 0 ? device->watch - 1u : SMLM_REGISTRATION_NONE,
	    (uint32_t)(s->held[0]->devices - device->devices), record, bytes);

	if (registration == SMLM_REGISTRATION_NONE)
		return (SMLM_ENROLLING_QUOTA);
	smlm_watches_set(peers->watches, device, registration);
	rest_watches(peers);
#ifndef SMLM_PEERS_SEED_WATCH_OWES_NOTHING
	/* Seeded fault: without this, what came before the watch is missed. */
	(void)smlm_registrations_fire(r, &s->inbox->mailbox, registration, 1,
	    *peers->clock);
#endif
	at[0] = smlm_registrations_token(r, registration);
	return (SMLM_ENROLLED);
}

/*
 * Registers a monitor of the process in s, with the finished record, on the one
 * whose address is at at, where its token goes; or finds no slot.
 */
static smlm_enrollment_t
enroll_monitor(const smlm_peers_t *peers, const smlm_process_slot_t *s,
    const uint8_t *record, uint32_t bytes, uint32_t *at)
{
	const smlm_address_t watched = { .slot = at[0], .generation = at[1] };
	smlm_registrations_t *r = &s->inbox->registrations;
	const uint32_t registration = smlm_registrations_monitor(r, watched,
	    record, bytes);

	if (registration == SMLM_REGISTRATION_NONE)
		return (SMLM_ENROLLING_QUOTA);
#ifndef SMLM_PEERS_SEED_LATE_MONITOR_WAITS
	/*
	 * No end of that process is to come.  Seeded fault: without this, the
	 * monitor waits for it, or for a process that has yet to begin.
	 */
	if (smlm_peer_at(peers, watched.slot, watched.generation) == NULL &&
	    !smlm_registrations_tell(r, &s->inbox->mailbox, registration, watched,
	    SMLM_ISA_END_KIND_ALREADY_ENDED, *peers->clock))
		__builtin_trap();
#else
	(void)peers;
#endif
	at[0] = smlm_registrations_token(r, registration);
	return (SMLM_ENROLLED);
}

void
smlm_peers_lent(smlm_held_t *device, smlm_lent_t lent)
{
#ifdef SMLM_PEERS_SEED_LENT_COPIED
	/* Seeded fault: the engine copies short loans, which nothing reads. */
	if (lent.bytes != NULL && lent.length <= sizeof(device->copy))
		__builtin_memcpy(device->copy, lent.bytes, lent.length);
#endif
	device->lent = lent;
}

/* Leaves the source of the devices' signals ready only while one is owed. */
static void
rest_watches(const smlm_peers_t *peers)
{
#ifdef SMLM_PEERS_SEED_WATCHES_STAY_READY
	/* Seeded fault: the source keeps its turn with nothing to deliver. */
	return;
#endif
	if (peers->watches->count == 0)
		(void)smlm_sched_rest_source(peers->sched,
		    peers->watches->source);
}

/*
 * Takes out what fires slot registration of the process in s, whose
 * registration has ended: its due time, or the watch of its device.
 */
static void
unlink_source(const smlm_peers_t *peers, const smlm_process_slot_t *s,
    uint32_t registration)
{
	const uint32_t device = smlm_registrations_watched(
	    &s->inbox->registrations, registration);

	smlm_peers_set_timer(peers, first_timer(s) + registration,
	    SMLM_DUE_NEVER);
	if (device == SMLM_REGISTRATION_NONE)
		return;
#ifdef SMLM_PEERS_SEED_WATCH_STAYS
	/* Seeded fault: a signal fires what the slot holds next. */
	return;
#endif
	smlm_watches_end(peers->watches, s->held[device], registration);
	rest_watches(peers);
}

void
smlm_peers_serve_watch(const smlm_peers_t *peers, const smlm_held_t *held)
{
	const smlm_process_slot_t *s = smlm_peer_live(peers, held->process);

	if (s == NULL)
		return;
	/* Not reached: the end of a registration takes its watch out. */
	if (!smlm_registrations_fire(&s->inbox->registrations,
	    &s->inbox->mailbox, held->watch - 1u, 1, *peers->clock))
		__builtin_trap();
	(void)smlm_sched_wake(peers->sched, peers->app, held->process);
}

void
smlm_peers_cancel(const smlm_peers_t *peers, uint32_t slot, uint32_t token)
{
	smlm_process_slot_t *s = peers == NULL ? NULL : &peers->slots[slot];
	uint32_t registration;

	if (s == NULL || s->inbox == NULL)
		return;
	registration = smlm_registrations_cancel(&s->inbox->registrations, token);
	if (registration == SMLM_REGISTRATION_NONE)
		return;
#ifndef SMLM_PEERS_SEED_CANCELED_STAYS_ARMED
	/* Seeded fault: without this, the slot's next registration fires early. */
	unlink_source(peers, s, registration);
#endif
}

/*
 * Lets the slots that the end of the process in slot slot frees be taken: the one
 * that its pending spawn took, whatever that one's cleanup still owes, and its
 * own if a program spawns into it and it is not retired.
 */
static void
free_slots(const smlm_peers_t *peers, uint32_t slot)
{
	const smlm_spawned_t *classes = peers->spawns.classes;
	smlm_process_slot_t *s = &peers->slots[slot];

#ifndef SMLM_PEERS_SEED_SLOT_KEPT
	/* Seeded fault: without this, no spawn takes that slot again. */
	if (s->taken != 0)
		smlm_spawns_open(&peers->spawns,
		    &classes[peers->slots[s->taken - 1].class_index],
		    s->taken - 1);
#endif
	s->taken = 0;
	if (slot < peers->started)
		return;
#ifndef SMLM_PEERS_SEED_RETIRED_TAKEN
	/* Seeded fault: without this, an address is given twice. */
	if (smlm_process_slot_retired(s))
		return;
#endif
	smlm_spawns_open(&peers->spawns, &classes[s->class_index], slot);
}

void
smlm_peers_end(const smlm_peers_t *peers, uint32_t slot, smlm_call_t end)
{
	smlm_process_slot_t *s = &peers->slots[slot];

	s->end_pc = smlm_process_pc(s->process).raw;
#ifndef SMLM_PEERS_SEED_CALLERS_STAY
	/* Seeded fault: without this, a fault is told with an earlier one's. */
	s->callers = (smlm_callers_t){ .base = 0 };
#endif
	if (end.result == SMLM_ISA_RESULT_FAULTED)
		s->callers.base = smlm_process_base(s->process).raw;
	s->process = NULL;
	s->end = end;
#ifndef SMLM_PEERS_SEED_FAULT_UNCOUNTED
	/* Seeded fault: without this, a later end in the slot hides a fault. */
	s->faults += end.result == SMLM_ISA_RESULT_FAULTED;
#endif
#ifndef SMLM_PEERS_SEED_GENERATION_KEPT
	/* Seeded fault: without this, an address reaches the next process. */
	s->generation++;
#endif
	s->starting = 0;
	s->discarded = 0;
	s->cleanup = owed_of_its_own(s) + watched_units(peers);
	free_slots(peers, slot);
}

/* The units of the cleanup of the process in s that search for no monitor. */
static uint32_t
owed_of_its_own(const smlm_process_slot_t *s)
{
	return (s->inbox == NULL ? SMLM_CLEANUP_MEMORY :
	    SMLM_CLEANUP_RING + s->inbox->registrations.count);
}

/* The units that visit every registration slot of the app. */
static uint32_t
watched_units(const smlm_peers_t *peers)
{
	const uint32_t slots =
	    peers->slots[peers->slot_count - 1].registrations_end;

#ifdef SMLM_PEERS_SEED_FIRST_WATCHES_ONLY
	/* Seeded fault: the search ends with its first unit. */
	return (slots != 0);
#endif
	return (slots / WATCHES_OF_A_UNIT + (slots % WATCHES_OF_A_UNIT != 0));
}

/*
 * Fires the monitors on the process that slot slot had last, among the
 * registration slots of the app that unit unit of the search visits, from 0, and
 * wakes their processes.
 */
static void
tell_watchers(const smlm_peers_t *peers, uint32_t slot, uint32_t unit)
{
	const smlm_process_slot_t *s = &peers->slots[slot], *watcher;
	const uint32_t all =
	    peers->slots[peers->slot_count - 1].registrations_end;
	const uint32_t from = unit * WATCHES_OF_A_UNIT;
	const uint32_t to = all - from < WATCHES_OF_A_UNIT ? all :
	    from + WATCHES_OF_A_UNIT;
	const smlm_address_t ended = { .slot = slot,
	    .generation = s->generation - 1 };
	const smlm_isa_end_kind_t how =
	    s->end.result == SMLM_ISA_RESULT_FAULTED ?
	    (smlm_isa_end_kind_t)s->end.fault : SMLM_ISA_END_KIND_RETURNED;
	uint32_t at = 0, first;

	for (uint32_t number = from; number < to; number++) {
#ifdef SMLM_PEERS_SEED_FIRST_WATCHER_ONLY
		/* Seeded fault: a unit visits one process. */
		if (number != from &&
		    number == peers->slots[at].registrations_end)
			break;
#endif
		if (number == from ||
		    number == peers->slots[at].registrations_end)
			at = slot_past(peers, peers->slot_count,
			    offsetof(smlm_process_slot_t, registrations_end),
			    number);
		watcher = &peers->slots[at];
		first = watcher->registrations_end -
		    watcher->inbox->registrations.count;
#ifndef SMLM_PEERS_SEED_ENDED_WATCHER_TOLD
		/* Seeded fault: without this, an ended process is told. */
		if (smlm_peer_live(peers, at) == NULL)
			continue;
#endif
		if (!smlm_registrations_tell(&watcher->inbox->registrations,
		    &watcher->inbox->mailbox, number - first, ended, how,
		    *peers->clock))
			continue;
#ifndef SMLM_PEERS_SEED_TOLD_WAKES_NOBODY
		/* Seeded fault: without this, a watcher sleeps through the end. */
#ifdef SMLM_PEERS_SEED_FIRST_SLOT_WOKEN
		/* Seeded fault: the app's first process is woken. */
		(void)smlm_sched_wake(peers->sched, peers->app, 0);
#else
		(void)smlm_sched_wake(peers->sched, peers->app, at);
#endif
#endif
	}
}

bool
smlm_peers_clean(const smlm_peers_t *peers, uint32_t slot,
    const smlm_code_t *code)
{
	smlm_process_slot_t *s = &peers->slots[slot];
	const uint32_t own = owed_of_its_own(s);
	uint32_t registration, discarded = 0;

	if (s->cleanup > own) {
		s->cleanup--;
		tell_watchers(peers, slot,
		    watched_units(peers) - 1 - (s->cleanup - own));
		return (true);
	}
	switch (s->cleanup) {
	case 0:
		__builtin_trap();
	case SMLM_CLEANUP_MEMORY:
#ifndef SMLM_PEERS_SEED_HEAP_STAYS
		/* Seeded fault: without this, the next process has less heap. */
		smlm_objects_reset(s->objects, code);
#else
		(void)code;
#endif
		s->cleanup = 0;
		settle_restart(peers, slot);
		return (false);
	case SMLM_CLEANUP_RING:
		discarded = smlm_mailbox_discard(&s->inbox->mailbox,
		    RECORDS_OF_A_UNIT);
#ifndef SMLM_PEERS_SEED_RING_STAYS
		if (smlm_mailbox_empty(&s->inbox->mailbox))
#endif
			s->cleanup = SMLM_CLEANUP_MEMORY;
		break;
	default:
		s->cleanup--;
		registration = s->cleanup - SMLM_CLEANUP_RING;
#ifndef SMLM_PEERS_SEED_REGISTRATIONS_STAY
		/* Seeded fault: without this, a registration outlives it. */
		discarded = smlm_registrations_clear(&s->inbox->registrations,
		    registration);
#endif
#ifndef SMLM_PEERS_SEED_TIMERS_STAY
		/* Seeded fault: without this, the next process has its timer. */
		unlink_source(peers, s, registration);
#endif
		break;
	}
#ifndef SMLM_PEERS_SEED_DISCARDS_UNCOUNTED
	/* Seeded fault: without this, nobody learns what was lost. */
	if (ckd_add(&s->discarded, s->discarded, discarded))
		s->discarded = UINT32_MAX;
#else
	(void)discarded;
#endif
	return (true);
}

/* What the end of a cleanup makes of the restart that the end decided, if any. */
static void
settle_restart(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_restarts_t *r = peers->slots[slot].restarts;

	if (!smlm_restarts_pending(r))
		return;
	if (peers->halted) {
		r->state = SMLM_RESTART_NONE;
		return;
	}
	r->state = SMLM_RESTART_WAITING;
	smlm_peers_wait_to_restart(peers, slot);
}

void
smlm_peers_wait_to_restart(const smlm_peers_t *peers, uint32_t slot)
{
	const smlm_process_slot_t *s = &peers->slots[slot];
	uint32_t entry;

#ifndef SMLM_PEERS_SEED_RESTART_IN_WAIT
	entry = smlm_slot_restart_entry(s);
#else
	/* Seeded fault: the restart takes the entry of its process's waits. */
	entry = smlm_slot_wait_entry(s);
#endif
	smlm_peers_set_timer(peers, entry, smlm_instant(*peers->clock,
	    s->restarts->wait));
}

void
smlm_peers_cancel_restart(const smlm_peers_t *peers, uint32_t slot)
{
	const smlm_process_slot_t *s = &peers->slots[slot];

	if (s->restarts == NULL || s->restarts->state != SMLM_RESTART_WAITING)
		return;
	s->restarts->state = SMLM_RESTART_NONE;
#ifndef SMLM_PEERS_SEED_WAIT_STAYS
	/* Seeded fault: without this, the host is woken for nothing. */
	smlm_peers_set_timer(peers, smlm_slot_restart_entry(s),
	    SMLM_DUE_NEVER);
#endif
}

/* A process with a clear stack that no program spawned has no argument. */
static void
settle_start(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_process_slot_t *s = &peers->slots[slot];

	if (s->starting == SMLM_STARTING_ARGUMENT && slot < peers->started)
		s->starting = SMLM_STARTING_CLEARED;
}

void
smlm_peers_prepare(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_process_slot_t *s = &peers->slots[slot];

#if !defined(SMLM_SPAWNS_SEED_TAKEN_TWICE) && \
    !defined(SMLM_PEERS_SEED_RETIRED_TAKEN)
	/* What the faults of those names meet: a process begins all the same. */
	if (s->home == NULL || !smlm_process_slot_can_begin(s))
		__builtin_trap();
#endif
	smlm_process_again(s->home);
	s->process = s->home;
#ifndef SMLM_PEERS_SEED_DRAWS_GO_ON
	s->draws = 0;
#else
	/* Seeded fault: what a process draws depends on the one before it. */
#endif
	/* A stack has fewer than 2^29 words. */
	s->starting = SMLM_STARTING_ARGUMENT +
	    (smlm_process_stack_words(s->home) + CLEARING_WORDS - 1) /
	    CLEARING_WORDS;
#ifdef SMLM_PEERS_SEED_STACK_STAYS
	/* Seeded fault: a process finds what its predecessor computed. */
	s->starting = SMLM_STARTING_ARGUMENT;
	settle_start(peers, slot);
#endif
#ifdef SMLM_PEERS_SEED_SERIAL_AFRESH
	/* Seeded fault: a kept address names a target of the next process. */
	s->serial = 0;
#endif
}

void
smlm_peers_begin(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_peers_prepare(peers, slot);
	(void)smlm_sched_wake(peers->sched, peers->app, slot);
}

bool
smlm_peers_clear(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_process_slot_t *s = &peers->slots[slot];
	const uint32_t words = smlm_process_stack_words(s->process);
	uint32_t from, to;

	/* The units that are left clear the words below these. */
	s->starting--;
	from = (s->starting - SMLM_STARTING_ARGUMENT) * CLEARING_WORDS;
	to = words - from < CLEARING_WORDS ? words : from + CLEARING_WORDS;
#ifndef SMLM_PEERS_SEED_CALLERS_CLEARED
	/* Seeded fault: without this, a restart loses the callers of a fault. */
	smlm_callers_read(&s->callers, s->stack, from);
#endif
	smlm_process_clear_stack(s->process, from, to);
	settle_start(peers, slot);
	return (s->starting > SMLM_STARTING_ARGUMENT);
}

bool
smlm_peers_expect(const smlm_peers_t *peers, uint32_t slot, uint32_t *to)
{
	smlm_process_slot_t *s = peers == NULL ? NULL : &peers->slots[slot];
	smlm_registrations_t *r;
	uint32_t registration;

	if (s == NULL || s->inbox == NULL)
		return (false);
#ifndef SMLM_PEERS_SEED_SERIAL_WRAPS
	/* Seeded fault: without this, a kept address names a later target. */
	if (s->serial == SMLM_LAST_SERIAL)
		return (false);
#endif
	r = &s->inbox->registrations;
	registration = smlm_registrations_expect(r, s->serial + 1);
	if (registration == SMLM_REGISTRATION_NONE)
		return (false);
	s->serial++;
	/* Admission holds the numbers of all pairs to a word. */
	to[0] = slot * peers->registrations + registration;
	to[1] = (uint32_t)s->serial;
	to[2] = (uint32_t)(s->serial >> 32);
	to[3] = smlm_registrations_token(r, registration);
	return (true);
}

smlm_sending_t
smlm_peers_reply(const smlm_peers_t *peers, smlm_objects_t *objects,
    uint32_t pc, uint32_t descriptor, const uint32_t *message, uint32_t *at)
{
	const smlm_owner_t owner = { .kind = SMLM_PENDING_MESSAGE, .pc = pc };
	const smlm_message_place_t *place;
	smlm_sending_t how = SMLM_SENDING_BAD_MESSAGE;
	smlm_message_walk_t walk;
	uint8_t *record;
	uint32_t bytes, slot, registration;

	if (peers == NULL)
		return (how);
	slot = owner_of(peers, at[0], &registration);
	/* Of a walk that is under way both have passed, and neither changes. */
	if (slot >= peers->slot_count ||
	    inbox_of(&peers->slots[slot], descriptor) == NULL)
		return (how);
#ifdef SMLM_PEERS_SEED_CLOSED_FIRST
	/* Seeded fault: the target decides before the walk. */
	if (peers->slots[slot].process == NULL) {
		*at = SMLM_ISA_SEND_OUTCOME_CLOSED;
		return (SMLM_SENDING_DONE);
	}
#endif
	record = smlm_objects_packing_room(objects, owner, &place);
	/* Not reached: no reply begins while an operation is pending. */
	if (record == NULL)
		__builtin_trap();
	switch (pack_step(objects, descriptor, message, record, place, &walk,
	    &bytes)) {
	case SMLM_PACKED:
		*at = answer(peers, at, record, bytes) ?
		    SMLM_ISA_SEND_OUTCOME_SENT : SMLM_ISA_SEND_OUTCOME_CLOSED;
		how = SMLM_SENDING_DONE;
		break;
	case SMLM_PACKING_GOES_ON:
		smlm_message_walk_keep(objects, owner, &walk.place);
		return (SMLM_SENDING_GOES_ON);
	case SMLM_PACKING_BAD_MESSAGE:
		break;
	case SMLM_PACKING_TOO_LARGE:
		*at = SMLM_ISA_SEND_OUTCOME_TOO_LARGE;
		how = SMLM_SENDING_DONE;
		break;
	}
	return (send_ends(objects, place, how));
}

/*
 * The process slot that the word of an address names, any word, with the number
 * of its registration slot in *registration.
 */
static uint32_t
owner_of(const smlm_peers_t *peers, uint32_t word, uint32_t *registration)
{
	const uint32_t slot = word / peers->registrations;

	*registration = word - slot * peers->registrations;
	return (slot);
}

/*
 * Answers the target whose address is at at, of a process slot of the app, with
 * the finished record and wakes its owner; or finds that it does not wait.
 */
static bool
answer(const smlm_peers_t *peers, const uint32_t *at, const uint8_t *record,
    uint32_t bytes)
{
	uint32_t registration;
	const uint32_t slot = owner_of(peers, at[0], &registration);
	const smlm_process_slot_t *s = &peers->slots[slot];

#ifndef SMLM_PEERS_SEED_ENDED_ANSWERED
	/* Seeded fault: without this, a target answers until it is cleared. */
	if (smlm_peer_live(peers, slot) == NULL)
		return (false);
#endif
	if (!smlm_registrations_answer(&s->inbox->registrations,
	    &s->inbox->mailbox, registration, at[1] | (uint64_t)at[2] << 32,
	    record, bytes, *peers->clock))
		return (false);
#ifndef SMLM_PEERS_SEED_REPLY_WAKES_NOBODY
	/* Seeded fault: without this, a client sleeps through its answer. */
	(void)smlm_sched_wake(peers->sched, peers->app, slot);
#endif
	return (true);
}

bool
smlm_peers_serve_timer(const smlm_peers_t *peers, uint32_t slot,
    uint32_t number)
{
	const smlm_process_slot_t *s = &peers->slots[slot];
	const uint64_t due = smlm_timers_due(peers->timers, peers->app, number);
	uint64_t next = SMLM_DUE_NEVER;

	if (s->restarts != NULL && number == smlm_slot_restart_entry(s))
		return (end_wait(peers, slot));
	s = smlm_peer_live(peers, slot);
	if (s == NULL) {
#ifdef SMLM_PEERS_SEED_ENDED_REPEATS
		/* Seeded fault: the entry of an ended process comes due for ever. */
		next = *peers->clock + 1;
#endif
		smlm_peers_set_timer(peers, number, next);
		return (false);
	}
	if (number != smlm_slot_wait_entry(s))
		next = fire_timer(peers, s->inbox, number - first_timer(s), due);
	smlm_peers_set_timer(peers, number, next);
#ifdef SMLM_PEERS_SEED_FIRING_WAKES_NOBODY
	/* Seeded fault: a process that waits sleeps through its timer. */
	if (number != smlm_slot_wait_entry(s))
		return (false);
#endif
	(void)smlm_sched_wake(peers->sched, peers->app, slot);
	return (false);
}

/*
 * The wait at the entry of slot slot's restarts is over, whose due time has
 * come: the process begins.  The entry is there only while the slot waits, and
 * a halt takes it out before the source of timers has another turn, so in an
 * app that has halted it is that of the app's own wait, which is left to the
 * caller: true then.
 */
static bool
end_wait(const smlm_peers_t *peers, uint32_t slot)
{
	const smlm_process_slot_t *s = &peers->slots[slot];
	smlm_restarts_t *r = s->restarts;

	smlm_peers_set_timer(peers, smlm_slot_restart_entry(s),
	    SMLM_DUE_NEVER);
	if (peers->halted)
		return (true);
	if (r->state != SMLM_RESTART_WAITING)
		__builtin_trap();
	r->state = SMLM_RESTART_NONE;
	if (r->begun < UINT32_MAX)
		r->begun++;
	smlm_peers_begin(peers, slot);
	return (false);
}

/*
 * Fires the timer in slot registration of the inbox, which was due at due, and
 * returns its next due time.
 */
static uint64_t
fire_timer(const smlm_peers_t *peers, smlm_inbox_t *inbox,
    uint32_t registration, uint64_t due)
{
	const uint64_t period = smlm_registrations_period(&inbox->registrations,
	    registration);
	smlm_late_t late = { .count = 1, .next = SMLM_DUE_NEVER };

	if (period != 0)
		late = smlm_late(*peers->clock, due, period);
	/* Not reached: the end of a registration takes its entry out. */
	if (!smlm_registrations_fire(&inbox->registrations, &inbox->mailbox,
	    registration, late.count, *peers->clock))
		__builtin_trap();
	return (late.next);
}

/*
 * The number of the first timer entry of the process in s, which has a mailbox:
 * that of its first registration slot, and with none that of its wait.
 */
static uint32_t
first_timer(const smlm_process_slot_t *s)
{
	return (smlm_slot_wait_entry(s) - s->inbox->registrations.count);
}

bool
smlm_peers_sleep(const smlm_peers_t *peers, uint32_t slot, uint64_t instant)
{
	uint64_t due = SMLM_CLOCK_END;
	bool over;

	if (peers == NULL)
		return (true);
#ifdef SMLM_PEERS_SEED_SLEEP_LOSES_MESSAGE
	/* Seeded fault: a message that finds its receiver asleep is lost. */
	if (peers->slots[slot].inbox != NULL)
		(void)smlm_mailbox_discard(&peers->slots[slot].inbox->mailbox,
		    1);
#endif
#ifdef SMLM_PEERS_SEED_MESSAGE_ENDS_SLEEP
	/* Seeded fault: an arrival ends a sleep as it ends a receive. */
	if (peers->slots[slot].inbox != NULL &&
	    !smlm_mailbox_empty(&peers->slots[slot].inbox->mailbox))
		return (true);
#endif
#ifndef SMLM_PEERS_SEED_SLEEP_ENDS_AT_INSTANT
	over = *peers->clock > instant;
#else
	/* Seeded fault: a sleep ends early by the part of a tick. */
	over = *peers->clock >= instant;
#endif
	if (over)
		due = SMLM_DUE_NEVER;
	else if (instant < SMLM_CLOCK_END)
		due = instant + 1;
	smlm_peers_set_timer(peers, smlm_slot_wait_entry(&peers->slots[slot]),
	    due);
	return (over);
}

uint64_t
smlm_peers_instant(const smlm_peers_t *peers, uint64_t us)
{
	return (peers != NULL ? smlm_instant(*peers->clock,
	    smlm_ticks(us, peers->tick_hz)) : 0);
}

/*
 * The mailbox of the process in s, or NULL where it has none or its records do
 * not follow descriptor, a number of the app's own image.
 */
static smlm_inbox_t *
inbox_of(const smlm_process_slot_t *s, uint32_t descriptor)
{
#ifndef SMLM_PEERS_SEED_ANY_DESCRIPTOR
	return (s->inbox != NULL && s->inbox->descriptor == descriptor ?
	    s->inbox : NULL);
#else
	/* Seeded fault: a value is walked by a table not the mailbox's. */
	(void)descriptor;
	return (s->inbox);
#endif
}

void
smlm_peers_set_timer(const smlm_peers_t *peers, uint32_t number, uint64_t due)
{
	if (!smlm_timers_set(peers->timers, peers->app, number, due))
		return;
#ifndef SMLM_PEERS_SEED_SOURCE_STAYS
	/* Seeded fault: without this, the source keeps its turn. */
	if (smlm_timers_earliest(peers->timers) > *peers->clock)
		(void)smlm_sched_rest_source(peers->sched, peers->timer_source);
#endif
}

void
smlm_peers_arm_deadline(const smlm_peers_t *peers, uint32_t slot, uint64_t due)
{
	/*
	 * A due time that has come would go ahead of other apps' entries again
	 * and again; the step that arms has compared it with the clock.
	 */
#ifndef SMLM_PEERS_SEED_ARMED_WHEN_PAST
	if (due <= *peers->clock)
		__builtin_trap();
#endif
	smlm_peers_set_timer(peers, smlm_slot_wait_entry(&peers->slots[slot]),
	    due < SMLM_CLOCK_END ? due : SMLM_CLOCK_END);
}

void
smlm_peers_remove_deadline(const smlm_peers_t *peers, uint32_t slot)
{
	smlm_peers_set_timer(peers, smlm_slot_wait_entry(&peers->slots[slot]),
	    SMLM_DUE_NEVER);
}

void
smlm_peers_number_registrations(const smlm_peers_t *peers)
{
	smlm_process_slot_t *s;
	uint32_t end = 0;

	for (uint32_t i = 0; i < peers->slot_count; i++) {
		s = &peers->slots[i];
		/* Each has a timer entry too, whose numbers fit a word. */
		if (s->inbox != NULL)
			end += s->inbox->registrations.count;
		s->registrations_end = end;
	}
}

uint32_t
smlm_peers_timer_slot(const smlm_peers_t *peers, uint32_t count, uint32_t number)
{
	return (slot_past(peers, count,
	    offsetof(smlm_process_slot_t, timers_end), number));
}

/*
 * The first of the first count slots of which the word at the offset ends, which
 * never falls from a slot to the next, is past number.
 */
static uint32_t
slot_past(const smlm_peers_t *peers, uint32_t count, size_t ends,
    uint32_t number)
{
	uint32_t low = 0, high = count, middle, end;

	while (low < high) {
#ifdef SMLM_TIMERS_COUNTED
		smlm_timers_work.probes++;
#endif
		middle = low + (high - low) / 2;
		__builtin_memcpy(&end, (const uint8_t *)&peers->slots[middle] +
		    ends, sizeof(end));
		if (end > number)
			high = middle;
		else
			low = middle + 1;
	}
	return (low);
}
