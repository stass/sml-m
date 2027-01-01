/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The store: the bytes of a snapshot as spec/store spells them, the slots that it judges,
 * what a value is handed and what it is set to, and the operations that each event costs
 * over a range of the boards' size.  The orders of events are test_store_cut's.
 */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fuzz_store.h"
#include "smlm_store_vectors.h"
#include "store_bytes.h"
#include "store_memory.h"
#include "unit.h"

enum {
	EXAMPLES = sizeof(smlm_store_example_entries) /
	    sizeof(smlm_store_example_entries[0]),
	NUMBER = SMLM_STORE_NUMBER_BYTES,
};

/* ---- a snapshot ---- */

static uint64_t
example_key(uint32_t i)
{
	uint64_t key = 0;

	for (uint32_t b = SMLM_STORE_KEY_BYTES; b-- > 0;)
		key = key << 8 | smlm_store_example_entries[i].key[b];
	return (key);
}

/* The specification's snapshot is made, byte for byte, of its entries, and read back. */
static void
test_example(smlm_unit_t *unit)
{
	const smlm_store_sequence_t none = { .slot = NULL };
	uint8_t bytes[EXAMPLES][8];
	smlm_store_value_t values[EXAMPLES];
	smlm_store_sequence_t sequence;
	smlm_store_slot_t slot;

	for (uint32_t i = 0; i < EXAMPLES; i++) {
		values[i] = (smlm_store_value_t){
			.key = example_key(i),
			.bytes = bytes[i],
			.kind = smlm_store_example_entries[i].kind,
			.most = NUMBER,
		};
		SMLM_CHECK_EQ(unit, smlm_store_set(&values[i],
		    smlm_store_example_entries[i].value,
		    smlm_store_example_entries[i].length),
		    SMLM_STORE_SET_CHANGED);
	}
	smlm_store_make(&slot, &none, values, EXAMPLES, SMLM_STORE_EXAMPLE_TURN);
	SMLM_CHECK(unit, memcmp(slot.bytes, smlm_store_example,
	    sizeof(smlm_store_example)) == 0);
	for (uint32_t i = sizeof(smlm_store_example); i < sizeof(slot.bytes); i++)
		SMLM_CHECK_EQ(unit, slot.bytes[i], SMLM_STORE_FILL_BYTE);

	SMLM_CHECK(unit, smlm_store_read(&slot, &sequence));
	SMLM_CHECK_EQ(unit, sequence.turn, SMLM_STORE_EXAMPLE_TURN);
	for (uint32_t i = 0; i < EXAMPLES; i++) {
		values[i].kept = false;
		smlm_store_hand(&sequence, &values[i]);
		SMLM_CHECK(unit, values[i].kept);
		SMLM_CHECK_EQ(unit, values[i].length,
		    smlm_store_example_entries[i].length);
		SMLM_CHECK(unit, memcmp(bytes[i],
		    smlm_store_example_entries[i].value, values[i].length) == 0);
	}
}

static void
put_le(uint8_t *at, uint32_t value)
{
	at[0] = (uint8_t)value;
	at[1] = (uint8_t)(value >> 8);
}

/*
 * Each slot that the specification judges, in a buffer of a slot's size.  The entries are
 * of one key, and a whole slot hands out the first.
 */
static void
test_slots_judged(smlm_unit_t *unit)
{
	enum { FORMAT = 4, USED = 6, ENTRIES = 12, KIND = 8, LENGTH = 9 };
	smlm_store_slot_t *slot = smlm_unit_alloc(sizeof(*slot));
	uint8_t bytes[UINT8_MAX];
	smlm_store_value_t value;
	smlm_store_sequence_t sequence = { .slot = NULL };

	SMLM_CHECK(unit, slot != NULL);
	for (uint32_t i = 0;
	    i < sizeof(smlm_store_found) / sizeof(smlm_store_found[0]); i++) {
		const smlm_store_found_t *found = &smlm_store_found[i];

		memset(slot, 0, sizeof(*slot));
		put_le(slot->bytes + FORMAT, found->format);
		put_le(slot->bytes + USED, found->used);
		for (uint32_t k = 0; k < found->length_count; k++) {
			uint8_t *entry = slot->bytes + ENTRIES +
			    found->lengths[k].at;

			entry[KIND] = SMLM_STORE_VALUE_KIND_BYTES;
			entry[LENGTH] = (uint8_t)found->lengths[k].length;
		}
		store_bytes_seal(slot);
		if (found->check_holds == 0)
			slot->bytes[SMLM_STORE_SLOT_BYTES - 1] ^= 0x80;
		if (smlm_store_read(slot, &sequence) != (found->whole != 0))
			smlm_unit_fail(unit, __FILE__, __LINE__, found->name);

		value = (smlm_store_value_t){ .key = 0, .bytes = bytes,
		    .kind = SMLM_STORE_VALUE_KIND_BYTES, .most = UINT8_MAX };
		smlm_store_hand(&sequence, &value);
		SMLM_CHECK_EQ(unit, value.kept,
		    found->whole != 0 && found->used != 0);
		if (value.kept)
			SMLM_CHECK_EQ(unit, value.length,
			    found->lengths[0].length);
		sequence = (smlm_store_sequence_t){ .slot = NULL };
	}
	free(slot);
}

/* ---- a value ---- */

/*
 * A number of three bytes that ends with the slot: the slot is whole, the entry is handed
 * to no value, and a save carries it along.
 */
static void
test_number_of_three_bytes(smlm_unit_t *unit)
{
	static const uint8_t long_value[SMLM_STORE_GREATEST_BYTES];
	static const uint8_t three[3] = { 1, 2, 3 };
	uint8_t *bytes = smlm_unit_alloc(NUMBER);
	smlm_store_slot_t *slot = smlm_unit_alloc(sizeof(*slot));
	smlm_store_value_t value = { .key = 8, .bytes = bytes,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER, .most = NUMBER };
	smlm_store_sequence_t sequence;
	smlm_store_slot_t made;

	SMLM_CHECK(unit, bytes != NULL && slot != NULL);
	store_bytes_begin(slot, 1);
	store_bytes_add(slot, &(store_entry_t){ 7, long_value,
	    SMLM_STORE_VALUE_KIND_BYTES, SMLM_STORE_ENTRIES_BYTES -
	    2 * SMLM_STORE_ENTRY_SIZE - sizeof(three) });
	store_bytes_add(slot, &(store_entry_t){ 8, three,
	    SMLM_STORE_VALUE_KIND_NUMBER, sizeof(three) });

	SMLM_CHECK(unit, smlm_store_read(slot, &sequence));
	smlm_store_hand(&sequence, &value);
	SMLM_CHECK(unit, !value.kept);
	smlm_store_make(&made, &sequence, &value, 1, 1);
	SMLM_CHECK(unit, memcmp(&made, slot, sizeof(made)) == 0);
	free(bytes);
	free(slot);
}

/* A value takes what its line admits, and is kept from the first time that it is set. */
static void
test_set(smlm_unit_t *unit)
{
	static const uint8_t zeros[NUMBER + 1], ones[NUMBER] = { 1, 1, 1, 1 };
	uint8_t number[NUMBER] = { 0 }, bytes[3];
	smlm_store_value_t best = { .key = 1, .bytes = number,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER, .most = NUMBER,
	    .length = NUMBER };
	smlm_store_value_t saved = { .key = 2, .bytes = bytes,
	    .kind = SMLM_STORE_VALUE_KIND_BYTES, .most = sizeof(bytes) };

	/* The first value, set, is kept; set again it is what it was. */
	SMLM_CHECK_EQ(unit, smlm_store_set(&best, zeros, NUMBER),
	    SMLM_STORE_SET_CHANGED);
	SMLM_CHECK(unit, best.kept);
	SMLM_CHECK_EQ(unit, smlm_store_set(&best, zeros, NUMBER),
	    SMLM_STORE_SET_SAME);
	SMLM_CHECK_EQ(unit, smlm_store_set(&best, ones, NUMBER - 1),
	    SMLM_STORE_SET_REFUSED);
	SMLM_CHECK_EQ(unit, smlm_store_set(&best, zeros, NUMBER + 1),
	    SMLM_STORE_SET_REFUSED);
	SMLM_CHECK_EQ(unit, number[0], 0);

	SMLM_CHECK_EQ(unit, smlm_store_set(&saved, NULL, 0),
	    SMLM_STORE_SET_CHANGED);
	SMLM_CHECK(unit, saved.kept);
	SMLM_CHECK_EQ(unit, smlm_store_set(&saved, NULL, 0), SMLM_STORE_SET_SAME);
	SMLM_CHECK_EQ(unit, smlm_store_set(&saved, ones, sizeof(bytes) + 1),
	    SMLM_STORE_SET_REFUSED);
	SMLM_CHECK_EQ(unit, saved.length, 0);
	SMLM_CHECK_EQ(unit, smlm_store_set(&saved, ones, sizeof(bytes)),
	    SMLM_STORE_SET_CHANGED);
	SMLM_CHECK_EQ(unit, smlm_store_set(&saved, ones, sizeof(bytes) - 1),
	    SMLM_STORE_SET_CHANGED);
	SMLM_CHECK_EQ(unit, smlm_store_set(&saved, NULL, 0),
	    SMLM_STORE_SET_CHANGED);
}

/* ---- what each event costs ---- */

/* The operations that were carried out, by their work. */
typedef struct counts {
	uint32_t	reads, erases, writes;
} counts_t;

/* A board of one number, with the last thing that its memory refuses to do. */
typedef struct board {
	store_memory_t		memory;
	smlm_store_t		store;
	smlm_store_value_t	value;
	uint8_t			bytes[NUMBER];
	counts_t		counts;
	smlm_range_work_t	refuses;
} board_t;

/* Carries out what the store names until it names nothing. */
static counts_t
carry_out(board_t *board)
{
	const smlm_store_slot_t *cells[STORE_CELLS];
	smlm_range_op_t op;
	bool succeeds;

	board->counts = (counts_t){ 0 };
	store_memory_reading(&board->memory, 0, cells);
	while ((op = smlm_store_next(&board->store)).work != SMLM_RANGE_NOTHING) {
		succeeds = op.work != board->refuses;
		if (op.work == SMLM_RANGE_READ) {
			board->counts.reads++;
			memcpy(op.to, cells[store_cell_of(&op)],
			    sizeof(smlm_store_slot_t));
		} else {
			board->counts.erases += op.work == SMLM_RANGE_ERASE;
			board->counts.writes += op.work == SMLM_RANGE_WRITE;
			if (succeeds)
				store_memory_completes(&board->memory, &op, 0);
			else
				store_memory_breaks_off(&board->memory, &op, 0);
		}
		smlm_store_ended(&board->store, succeeds);
	}
	return (board->counts);
}

static counts_t
start(board_t *board, uint32_t values)
{
	board->value = (smlm_store_value_t){ .key = 1, .bytes = board->bytes,
	    .kind = SMLM_STORE_VALUE_KIND_NUMBER, .most = NUMBER };
	smlm_store_begin(&board->store, &board->value, values);
	return (carry_out(board));
}

static counts_t
save(board_t *board, uint32_t number)
{
	uint8_t bytes[NUMBER] = { (uint8_t)number, (uint8_t)(number >> 8) };

	smlm_store_change(&board->store, 0, bytes, sizeof(bytes));
	return (carry_out(board));
}

static uint32_t
number_of(const board_t *board)
{
	return (board->bytes[0] | (uint32_t)board->bytes[1] << 8);
}

static board_t *
new_board(void)
{
	board_t *board = smlm_unit_alloc(sizeof(*board));

	if (board == NULL)
		abort();
	board->refuses = SMLM_RANGE_NOTHING;
	store_memory_erase(&board->memory);
	return (board);
}

#define	CHECK_COUNTS(unit, got, want_reads, want_erases, want_writes) do {	\
	const counts_t counted = (got);					\
									\
	SMLM_CHECK_EQ((unit), counted.reads, (want_reads));		\
	SMLM_CHECK_EQ((unit), counted.erases, (want_erases));		\
	SMLM_CHECK_EQ((unit), counted.writes, (want_writes));		\
} while (0)

/*
 * A start reads each slot once.  Its first save is an erase and a write, and so is each
 * one that finds the unit full; every other is a write.  Twice around the range, a start
 * in every unit reads the last save.
 */
static void
test_counts(smlm_unit_t *unit)
{
	board_t *board = new_board();
	uint32_t number = 0;

	for (uint32_t round = 0; round < 2 * SMLM_STORE_UNITS; round++) {
		CHECK_COUNTS(unit, start(board, 1), STORE_CELLS, 0, 0);
		SMLM_CHECK_EQ(unit, number_of(board), number);
		CHECK_COUNTS(unit, save(board, ++number), 0, 1, 1);
		CHECK_COUNTS(unit, save(board, number), 0, 0, 0);
		for (uint32_t i = 1; i < SMLM_STORE_SLOTS; i++)
			CHECK_COUNTS(unit, save(board, ++number), 0, 0, 1);
		CHECK_COUNTS(unit, save(board, ++number), 0, 1, 1);
	}
	free(board);
}

static void
test_counts_without_values(smlm_unit_t *unit)
{
	board_t *board = new_board();

	CHECK_COUNTS(unit, start(board, 0), 0, 0, 0);
	SMLM_CHECK_EQ(unit, board->store.state, SMLM_STORE_SAVING);
	free(board);
}

/* Nothing follows a refusal in its start, and the next start goes on as ever. */
static void
test_counts_refused(smlm_unit_t *unit)
{
	board_t *board = new_board();

	start(board, 1);
	save(board, 1);

	start(board, 1);
	board->refuses = SMLM_RANGE_ERASE;
	CHECK_COUNTS(unit, save(board, 2), 0, 1, 0);
	SMLM_CHECK_EQ(unit, board->store.state, SMLM_STORE_ENDED);
	CHECK_COUNTS(unit, save(board, 3), 0, 0, 0);
	SMLM_CHECK_EQ(unit, number_of(board), 3);

	board->refuses = SMLM_RANGE_WRITE;
	start(board, 1);
	SMLM_CHECK_EQ(unit, number_of(board), 1);
	CHECK_COUNTS(unit, save(board, 2), 0, 1, 1);
	SMLM_CHECK_EQ(unit, board->store.state, SMLM_STORE_ENDED);
	CHECK_COUNTS(unit, save(board, 3), 0, 0, 0);

	board->refuses = SMLM_RANGE_READ;
	memset(board->bytes, 0, sizeof(board->bytes));
	CHECK_COUNTS(unit, start(board, 1), 1, 0, 0);
	SMLM_CHECK_EQ(unit, board->store.state, SMLM_STORE_UNREAD);
	SMLM_CHECK_EQ(unit, number_of(board), 0);
	CHECK_COUNTS(unit, save(board, 3), 0, 0, 0);

	board->refuses = SMLM_RANGE_NOTHING;
	start(board, 1);
	SMLM_CHECK_EQ(unit, number_of(board), 1);
	CHECK_COUNTS(unit, save(board, 2), 0, 1, 1);
	free(board);
}

/* The store's RAM is two snapshots and what it knows of the range. */
static void
test_ram(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, sizeof(smlm_store_t) <=
	    2 * sizeof(smlm_store_slot_t) + 120);
}

/* ---- the fuzz target ---- */

/* The example and each slot that the specification judges, through the target. */
static void
test_fuzz_promises(smlm_unit_t *unit)
{
	uint8_t input[2 + sizeof(smlm_store_slot_t)];

	memset(input, SMLM_STORE_FILL_BYTE, sizeof(input));
	input[1] = NUMBER;
	memcpy(input + 2, smlm_store_example, sizeof(smlm_store_example));
	for (uint8_t mode = 0; mode < 2; mode++)
		for (size_t size = 0; size <= sizeof(input); size++) {
			input[0] = mode;
			smlm_fuzz_store(input, size);
		}
	SMLM_CHECK(unit, true);
}

static void
test_findings_replay(smlm_unit_t *unit)
{
	static uint8_t input[1 << 12];
	struct dirent *entry;
	char path[1024];
	FILE *file;
	DIR *dir = opendir(SMLM_FUZZ_STORE_FINDINGS);
	size_t size;
	int n;

	SMLM_CHECK(unit, dir != NULL);
	while (dir != NULL && (entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		n = snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_STORE_FINDINGS, entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "rb")) == NULL) {
			smlm_unit_fail(unit, __FILE__, __LINE__, entry->d_name);
			break;
		}
		size = fread(input, 1, sizeof(input), file);
		fclose(file);
		smlm_fuzz_store(input, size);
	}
	if (dir != NULL)
		closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_example),
	SMLM_UNIT_CASE(test_slots_judged),
	SMLM_UNIT_CASE(test_number_of_three_bytes),
	SMLM_UNIT_CASE(test_set),
	SMLM_UNIT_CASE(test_counts),
	SMLM_UNIT_CASE(test_counts_without_values),
	SMLM_UNIT_CASE(test_counts_refused),
	SMLM_UNIT_CASE(test_ram),
	SMLM_UNIT_CASE(test_fuzz_promises),
	SMLM_UNIT_CASE(test_findings_replay),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
