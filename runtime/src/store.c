/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "store.h"

#include <stddef.h>

#include "run_line.h"

/* An entry, and its value where it lies. */
typedef struct entry {
	smlm_store_entry_fields_t	 states;
	const uint8_t			*value;
} entry_t;

static uint32_t
entry_bytes(const entry_t *entry)
{
	return (SMLM_STORE_ENTRY_SIZE + (uint32_t)entry->states.length);
}

/*
 * The entry that begins at byte at of the sequence, which is no later than its end.
 * False where the sequence has no whole entry there, as at its end.
 */
static bool
entry_at(const smlm_store_sequence_t *sequence, uint32_t at, entry_t *entry)
{
	const uint32_t left = sequence->used - at;
	const uint8_t *bytes;

	if (left < SMLM_STORE_ENTRY_SIZE)
		return (false);
	bytes = &sequence->slot->bytes[SMLM_STORE_HEAD_SIZE + at];
	smlm_store_get_entry(bytes, &entry->states);
	entry->value = bytes + SMLM_STORE_ENTRY_SIZE;
#ifndef SMLM_STORE_SEED_LENGTH_UNBOUNDED
	return (entry_bytes(entry) <= left);
#else
	/* Seeded fault: a length is used before it is bounded. */
	return (true);
#endif
}

static uint32_t
check_of(const smlm_store_slot_t *slot)
{
	return (smlm_run_crc_end(smlm_run_crc_add(smlm_run_crc_begin(),
	    &slot->bytes[SMLM_STORE_CHECKED_FROM],
	    SMLM_STORE_SLOT_BYTES - SMLM_STORE_CHECKED_FROM)));
}

bool
smlm_store_read(const smlm_store_slot_t *slot, smlm_store_sequence_t *sequence)
{
	smlm_store_head_fields_t head;
	smlm_store_sequence_t found;
	entry_t entry;
	uint32_t at = 0;

	smlm_store_get_head(slot->bytes, &head);
	/* An erased slot states no format, and costs no pass over its bytes. */
	if (head.format != SMLM_STORE_FORMAT || head.check != check_of(slot))
		return (false);
	if (head.used > SMLM_STORE_ENTRIES_BYTES)
		return (false);

	found = (smlm_store_sequence_t){
		.slot = slot,
		.used = head.used,
		.turn = head.turn,
	};
	while (at < found.used) {
		if (!entry_at(&found, at, &entry))
			return (false);
		at += entry_bytes(&entry);
	}
	*sequence = found;
	return (true);
}

/* Whether value takes length bytes; it has room for no others. */
static bool
admits(const smlm_store_value_t *value, uint32_t length)
{
	if (value->kind == SMLM_STORE_VALUE_KIND_NUMBER)
#ifndef SMLM_STORE_SEED_NUMBER_OF_ANY_LENGTH
		return (length == SMLM_STORE_NUMBER_BYTES);
#else
		/* Seeded fault: a number shorter than a number is one. */
		return (length <= SMLM_STORE_NUMBER_BYTES);
#endif
	return (length <= value->most);
}

/* The value is what the length bytes at bytes are, a length that its line admits. */
static void
keep(smlm_store_value_t *value, const uint8_t *bytes, uint32_t length)
{
	if (length != 0)
		__builtin_memcpy(value->bytes, bytes, length);
	value->length = (uint8_t)length;
	value->kept = true;
}

void
smlm_store_hand(const smlm_store_sequence_t *sequence,
    smlm_store_value_t *value)
{
	entry_t entry;

	for (uint32_t at = 0; entry_at(sequence, at, &entry);
	    at += entry_bytes(&entry)) {
#ifndef SMLM_STORE_SEED_KEY_UNREAD
		if (entry.states.key != value->key)
			continue;
#else
		/* Seeded fault: an entry is taken for its kind and length. */
#endif
#ifdef SMLM_STORE_SEED_LENGTH_EXACT
		/* Seeded fault: a shorter value than the line's longest is not handed. */
		if (entry.states.length != value->most)
			return;
#endif
#ifdef SMLM_STORE_SEED_LINE_IGNORED
		/* Seeded fault: a value is handed bytes past its line's longest. */
		if (entry.states.kind == SMLM_STORE_VALUE_KIND_BYTES &&
		    value->kind == SMLM_STORE_VALUE_KIND_BYTES) {
			keep(value, entry.value, entry.states.length);
			return;
		}
#endif
		if (entry.states.kind == value->kind &&
		    admits(value, entry.states.length))
			keep(value, entry.value, entry.states.length);
#ifndef SMLM_STORE_SEED_LAST_OF_KEY
		return;
#else
		/* Seeded fault: a later entry of the key counts. */
#endif
	}
}

smlm_store_set_t
smlm_store_set(smlm_store_value_t *value, const uint8_t *bytes, uint32_t length)
{
	if (!admits(value, length))
		return (SMLM_STORE_SET_REFUSED);
	if (value->kept && length == value->length &&
	    (length == 0 || __builtin_memcmp(value->bytes, bytes, length) == 0))
		return (SMLM_STORE_SET_SAME);

	keep(value, bytes, length);
	return (SMLM_STORE_SET_CHANGED);
}

/* Puts entry behind the *used bytes of entries in slot; false if it has no room. */
static bool
append(smlm_store_slot_t *slot, uint32_t *used, const entry_t *entry)
{
	uint8_t *to = &slot->bytes[SMLM_STORE_HEAD_SIZE + *used];

	if (entry_bytes(entry) > SMLM_STORE_ENTRIES_BYTES - *used)
		return (false);
	smlm_store_put_entry(to, &entry->states);
	if (entry->states.length != 0)
		__builtin_memcpy(to + SMLM_STORE_ENTRY_SIZE, entry->value,
		    entry->states.length);
	*used += entry_bytes(entry);
	return (true);
}

/* Whether a value that is kept has this key, so that its entry stands in front. */
static bool
stands_in_front(const smlm_store_value_t *values, uint32_t count, uint64_t key)
{
	for (uint32_t i = 0; i < count; i++)
#ifndef SMLM_STORE_SEED_KEY_CLAIMED
		if (values[i].kept && values[i].key == key)
#else
		/* Seeded fault: a value that is not set takes its key's entry away. */
		if (values[i].key == key)
#endif
			return (true);
	return (false);
}

smlm_store_sequence_t
smlm_store_make(smlm_store_slot_t *slot, const smlm_store_sequence_t *before,
    const smlm_store_value_t *values, uint32_t count, uint32_t turn)
{
	smlm_store_head_fields_t head;
	entry_t entry;
	uint32_t used = 0;
	bool has_room = true;

	__builtin_memset(slot, SMLM_STORE_FILL_BYTE, sizeof(*slot));

	for (uint32_t i = 0; has_room && i < count; i++) {
		if (!values[i].kept)
			continue;
		entry = (entry_t){
			.states = {
				.key = values[i].key,
				.kind = (uint8_t)values[i].kind,
				.length = values[i].length,
			},
			.value = values[i].bytes,
		};
		has_room = append(slot, &used, &entry);
	}
#ifdef SMLM_STORE_SEED_OWN_ENTRIES_ALONE
	/* Seeded fault: what other programs kept is left out. */
	has_room = false;
#endif
	for (uint32_t at = 0; has_room && entry_at(before, at, &entry);
	    at += entry_bytes(&entry)) {
		if (stands_in_front(values, count, entry.states.key))
			continue;
		has_room = append(slot, &used, &entry);
#ifdef SMLM_STORE_SEED_GAP_FILLED
		/* Seeded fault: a shorter entry stands behind one without room. */
		has_room = true;
#endif
	}

	head = (smlm_store_head_fields_t){
		.format = SMLM_STORE_FORMAT,
		.used = (uint16_t)used,
		.turn = turn,
	};
	smlm_store_put_head(slot->bytes, &head);
	head.check = check_of(slot);
	smlm_store_put_head(slot->bytes, &head);
	return ((smlm_store_sequence_t){
		.slot = slot,
		.used = used,
		.turn = turn,
	});
}
