/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "fuzz_store.h"

#include <stdlib.h>
#include <string.h>

#include "kept_bytes.h"
#include "smlmicro.h"
#include "store_bytes.h"
#include "store_range.h"

enum {
	SLOTS = 4,		/* the most of an input */
	VALUES = 2,
};

static void
require(bool promise)
{
	if (!promise)
		abort();
}

/* An allocation of exactly bytes, or of one for none. */
static void *
allocate(size_t bytes)
{
	void *at = malloc(bytes != 0 ? bytes : 1);

	require(at != NULL);
	return (at);
}

/*
 * The values of a program: a number under the key of the content's first entry, and one
 * of bytes, most at the most, under the key of its last one where that is another.
 */
static uint32_t
make_values(smlm_store_value_t values[static VALUES],
    const store_content_t *content, uint8_t most)
{
	const uint64_t first = content->count != 0 ? content->entries[0].key : 1;
	const uint64_t last = content->count != 0 ?
	    content->entries[content->count - 1].key : 2;

	values[0] = (smlm_store_value_t){
		.key = first,
		.bytes = allocate(SMLM_STORE_NUMBER_BYTES),
		.kind = SMLM_STORE_VALUE_KIND_NUMBER,
		.most = SMLM_STORE_NUMBER_BYTES,
	};
	values[1] = (smlm_store_value_t){
		.key = last,
		.bytes = allocate(most),
		.kind = SMLM_STORE_VALUE_KIND_BYTES,
		.most = most,
	};
	return (first == last ? 1 : 2);
}

static void
check_handed(const store_content_t *content, const smlm_store_value_t *value)
{
	const store_entry_t *entry = NULL;
	bool is_due;

	for (uint32_t i = content->count; i-- > 0;)
		if (content->entries[i].key == value->key)
			entry = &content->entries[i];
	is_due = entry != NULL && entry->kind == (uint32_t)value->kind &&
	    (value->kind == SMLM_STORE_VALUE_KIND_NUMBER ? entry->length == 4 :
	    entry->length <= value->most);
	require(value->kept == is_due);
	if (is_due)
		require(value->length == entry->length &&
		    memcmp(value->bytes, entry->value, entry->length) == 0);
}

/* The save that is due behind content, by the writer of the tests. */
static void
write_due(smlm_store_slot_t *slot, const store_content_t *content,
    const smlm_store_value_t *values, uint32_t count, uint32_t turn)
{
	store_entry_t entry;
	uint32_t room = SMLM_STORE_ENTRIES_BYTES;
	bool stands;

	store_bytes_begin(slot, turn);
	for (uint32_t i = 0; i < count + content->count; i++) {
		stands = i < count && values[i].kept;
		if (stands)
			entry = (store_entry_t){ values[i].key, values[i].bytes,
			    values[i].kind, values[i].length };
		if (i >= count) {
			entry = content->entries[i - count];
			stands = true;
			for (uint32_t v = 0; v < count; v++)
				if (values[v].kept && values[v].key == entry.key)
					stands = false;
		}
		if (!stands)
			continue;
		if (entry.length + 10 > room)
			return;
		room -= entry.length + 10;
		store_bytes_add(slot, &entry);
	}
}

/* Reads slot alone, hands its entries out and makes a save behind it. */
static void
check_slot(const smlm_store_slot_t *slot, uint8_t most)
{
	smlm_store_slot_t *made = allocate(sizeof(*made));
	smlm_store_value_t values[VALUES];
	smlm_store_sequence_t sequence = { .slot = NULL };
	smlm_store_slot_t due;
	store_content_t content;
	uint32_t count;
	const bool is_whole = store_bytes_read(slot, &content);

	require(smlm_store_read(slot, &sequence) == is_whole);
	require(is_whole ? sequence.slot == slot &&
	    sequence.turn == content.turn : sequence.slot == NULL);

	count = make_values(values, &content, most);
	for (uint32_t i = 0; i < count; i++) {
		smlm_store_hand(&sequence, &values[i]);
		check_handed(&content, &values[i]);
	}
	sequence = smlm_store_make(made, &sequence, values, count, 7);
	write_due(&due, &content, values, count, 7);
	require(memcmp(made, &due, sizeof(due)) == 0);
	require(smlm_store_read(made, &sequence));

	for (uint32_t i = 0; i < VALUES; i++)
		free(values[i].bytes);
	free(made);
}

/* Carries out what the store names until it names nothing. */
static void
carry_out(smlm_store_t *store, smlm_store_slot_t *range)
{
	smlm_range_op_t op;
	smlm_store_slot_t *cell;

	while (smlm_store_wake(store) != SMLM_NEVER) {
		op = smlm_store_next(store, smlm_store_wake(store));
		if (op.work == SMLM_RANGE_NOTHING)
			continue;
		require(op.unit < SMLM_STORE_UNITS && op.slot < SMLM_STORE_SLOTS);
		cell = &range[op.unit * SMLM_STORE_SLOTS + op.slot];
		if (op.work == SMLM_RANGE_READ)
			memcpy(op.to, cell, sizeof(*cell));
		else if (op.work == SMLM_RANGE_WRITE)
			memcpy(cell, op.from, sizeof(*cell));
		else
			memset(cell, SMLM_STORE_FILL_BYTE,
			    SMLM_STORE_SLOTS * sizeof(*cell));
		smlm_store_ended(store, true);
	}
}

/* A start over the range, a save, and the start behind it. */
static void
check_range(smlm_store_slot_t *range)
{
	static const uint8_t number[SMLM_STORE_NUMBER_BYTES] = { 1, 2, 3, 4 };
	uint8_t bytes[SMLM_STORE_NUMBER_BYTES] = { 0 };
	smlm_store_value_t value = {
		.key = 3,
		.bytes = bytes,
		.kind = SMLM_STORE_VALUE_KIND_NUMBER,
		.most = sizeof(bytes),
	};
	smlm_store_t *store = allocate(sizeof(*store));
	uint32_t turn;

	smlm_store_begin(store, &value, 1, 1000, 1000);
	carry_out(store, range);
	require(store->state == SMLM_STORE_SAVING);
	turn = store->sequence.turn;
	if (smlm_store_change(store, 0, number, sizeof(number), 0) ==
	    SMLM_STORE_SET_CHANGED)
		carry_out(store, range);
	if (turn == SMLM_STORE_GREATEST_TURN) {
		free(store);
		return;
	}
	value.kept = false;
	smlm_store_begin(store, &value, 1, 1000, 1000);
	carry_out(store, range);
	require(value.kept && memcmp(bytes, number, sizeof(number)) == 0);
	free(store);
}

void
smlm_fuzz_store(const uint8_t *data, size_t size)
{
	const size_t range_bytes = sizeof(smlm_store_slot_t) *
	    SMLM_STORE_UNITS * SMLM_STORE_SLOTS;
	smlm_store_slot_t *range, *slot;
	uint8_t most;
	size_t slots;

	if (size < 2)
		return;
	most = data[1];
	range = allocate(range_bytes);
	memset(range, SMLM_STORE_FILL_BYTE, range_bytes);
	slots = (size - 2 + SMLM_STORE_SLOT_BYTES - 1) / SMLM_STORE_SLOT_BYTES;
	if (slots > SLOTS)
		slots = SLOTS;

	slot = allocate(sizeof(*slot));
	for (size_t i = 0; i < slots; i++) {
		const size_t at = 2 + i * SMLM_STORE_SLOT_BYTES;
		const size_t left = size - at;

		memcpy(&range[i], data + at,
		    left < sizeof(*slot) ? left : sizeof(*slot));
		if (data[0] != SMLM_FUZZ_STORE_AS_IT_IS) {
			range[i].bytes[4] = 1;
			range[i].bytes[5] = 0;
			kept_bytes_seal(&range[i]);
		}
		*slot = range[i];
		check_slot(slot, most);
	}
	free(slot);
	check_range(range);
	free(range);
}

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	smlm_fuzz_store(data, size);
	return (0);
}
