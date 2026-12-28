/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start copies of the drivers' row (copy_row.c), for each set of kinds over a row
 * of three parts, in memory that a program before it has written all over: the parts from
 * the first of a kind named on, whole and from their own place in flash, and nothing
 * before them.
 */

#include <stdio.h>

#include "drivers.h"

enum { WORDS = 12, KINDS = 5, BEFORE = 0xdead };

/* The start of each kind's part, in no order; two share the first, and one has none. */
static const size_t starts[] = { 4, 0, 9, 0 };
static const size_t kind_of[] = { 3, 0, 1, 4 };

int
main(void)
{
	static const smlm_kind_t kinds[KINDS];
	uint32_t load[WORDS], memory[WORDS];
	smlm_rp2_part_t parts[4];
	const smlm_rp2_row_t row = { .start = memory, .end = memory + WORDS,
	    .load = load, .parts = parts, .count = 4 };
	size_t want;
	int failures = 0;

	for (uint32_t i = 0; i < WORDS; i++)
		load[i] = 100 + i;
	for (size_t i = 0; i < 4; i++)
		parts[i] = (smlm_rp2_part_t){ .kind = &kinds[kind_of[i]],
		    .start = memory + starts[i] };
	for (uint32_t named = 0; named < 1u << KINDS; named++) {
		want = WORDS;
		for (size_t i = 0; i < 4; i++)
			if ((named & 1u << kind_of[i]) != 0 && starts[i] < want)
				want = starts[i];
		for (size_t i = 0; i < WORDS; i++)
			memory[i] = BEFORE;
		if (smlm_rp2_copy_row(&row, kinds, named) != memory + want) {
			printf("kinds %#x: another start\n", (unsigned)named);
			failures++;
		}
		for (size_t i = 0; i < WORDS; i++)
			if (memory[i] != (i < want ? BEFORE : load[i])) {
				printf("kinds %#x: word %zu holds %u\n",
				    (unsigned)named, i, (unsigned)memory[i]);
				failures++;
			}
	}
	return (failures == 0 ? 0 : 1);
}
