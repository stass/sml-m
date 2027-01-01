/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the store's fuzz target into the directory its argument
 * names: whole snapshots, and snapshots that pass the check and are wrong inside, among
 * them a number of three bytes that ends where the slot does.
 */

#include <stdio.h>
#include <string.h>

#include "fuzz_store.h"
#include "store_bytes.h"

/* The places of a length in a slot whose first entry begins at byte at. */
enum { USED = 6, FIRST = 12, LENGTH = 9 };

static const uint8_t fives[SMLM_STORE_GREATEST_BYTES] = { 5, 5, 5, 5, 5, 5 };

/*
 * Writes count slots to dir/name, as they stand or sealed by the target, for a line of
 * bytes of 100; gives 0, or 1 when it cannot.
 */
static int
write_seed(const char *dir, const char *name, uint8_t mode,
    const smlm_store_slot_t *slots, size_t count)
{
	const uint8_t head[2] = { mode, 100 };
	char path[1024];
	FILE *file;
	int n = snprintf(path, sizeof(path), "%s/%s", dir, name);

	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_store_seeds: cannot write %s\n", name);
		return (1);
	}
	if (fwrite(head, 1, sizeof(head), file) != sizeof(head) ||
	    fwrite(slots, sizeof(*slots), count, file) != count) {
		fclose(file);
		return (1);
	}
	return (fclose(file) != 0);
}

static smlm_store_slot_t
snapshot(uint32_t turn)
{
	smlm_store_slot_t slot;

	store_bytes_begin(&slot, turn);
	return (slot);
}

static void
add(smlm_store_slot_t *slot, uint64_t key, smlm_store_value_kind_t kind,
    uint32_t length)
{
	store_bytes_add(slot, &(store_entry_t){ .key = key, .value = fives,
	    .kind = kind, .length = length });
}

int
main(int argc, char **argv)
{
	smlm_store_slot_t slots[3];
	int failed = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_store_seeds DIR\n");
		return (2);
	}
	slots[0] = snapshot(1);
	add(&slots[0], 3, SMLM_STORE_VALUE_KIND_NUMBER, SMLM_STORE_NUMBER_BYTES);
	slots[1] = snapshot(2);
	add(&slots[1], 4, SMLM_STORE_VALUE_KIND_BYTES, 0);
	add(&slots[1], 5, SMLM_STORE_VALUE_KIND_BYTES, 100);
	slots[2] = snapshot(2);
	failed |= write_seed(argv[1], "three_saves", SMLM_FUZZ_STORE_AS_IT_IS,
	    slots, 3);

	slots[0] = snapshot(SMLM_STORE_GREATEST_TURN);
	add(&slots[0], 6, SMLM_STORE_VALUE_KIND_BYTES, SMLM_STORE_GREATEST_BYTES);
	failed |= write_seed(argv[1], "last_turn_and_full",
	    SMLM_FUZZ_STORE_AS_IT_IS, slots, 1);

	slots[0] = snapshot(1);
	add(&slots[0], 7, SMLM_STORE_VALUE_KIND_BYTES,
	    SMLM_STORE_ENTRIES_BYTES - 2 * SMLM_STORE_ENTRY_SIZE - 3);
	add(&slots[0], 8, SMLM_STORE_VALUE_KIND_NUMBER, 3);
	failed |= write_seed(argv[1], "number_of_three_at_the_end",
	    SMLM_FUZZ_STORE_AS_IT_IS, slots, 1);
	/* The same number said to have its four bytes, the last past the slot. */
	slots[0].bytes[SMLM_STORE_SLOT_BYTES - 4] = SMLM_STORE_NUMBER_BYTES;
	failed |= write_seed(argv[1], "value_past_the_slot",
	    SMLM_FUZZ_STORE_SEALED, slots, 1);

	/* The target's line of bytes admits 100. */
	slots[0] = snapshot(1);
	add(&slots[0], 7, SMLM_STORE_VALUE_KIND_NUMBER, SMLM_STORE_NUMBER_BYTES);
	add(&slots[0], 8, SMLM_STORE_VALUE_KIND_BYTES, 101);
	failed |= write_seed(argv[1], "value_past_its_line",
	    SMLM_FUZZ_STORE_AS_IT_IS, slots, 1);

	slots[0] = snapshot(1);
	add(&slots[0], 9, SMLM_STORE_VALUE_KIND_NUMBER, 4);
	add(&slots[0], 9, SMLM_STORE_VALUE_KIND_BYTES, 4);
	failed |= write_seed(argv[1], "key_twice", SMLM_FUZZ_STORE_AS_IT_IS,
	    slots, 1);
	slots[0].bytes[FIRST + LENGTH] = 30;
	failed |= write_seed(argv[1], "value_past_the_entries",
	    SMLM_FUZZ_STORE_SEALED, slots, 1);
	slots[0].bytes[USED] = SMLM_STORE_ENTRIES_BYTES + 1;
	failed |= write_seed(argv[1], "entries_past_the_slot",
	    SMLM_FUZZ_STORE_SEALED, slots, 1);
	return (failed);
}
