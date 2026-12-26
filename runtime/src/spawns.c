/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The classes that a program spawns and their free slots: spawns.h.
 */

#include <stdint.h>

#include "spawns.h"

/* The slots that a bit of a word stands for, or the bits of the level below. */
#define	BITS	32u

static_assert(UINT64_C(1) * BITS * BITS * BITS * BITS > UINT16_MAX,
    "the levels hold every class");

/* The levels of a tree, the lowest first: how many, and the words before each. */
typedef struct {
	uint32_t	at[SMLM_SPAWNS_LEVELS];
	uint32_t	count;
	uint32_t	words;
} levels_t;

static levels_t
levels_of(uint32_t slots)
{
	levels_t l = { .count = 0 };
	uint32_t bits = slots, words;

	do {
		words = (bits + BITS - 1) / BITS;
		l.at[l.count++] = l.words;
		l.words += words;
		bits = words;
	} while (words > 1);
	return (l);
}

uint32_t
smlm_spawns_words(uint32_t slots)
{
	return (levels_of(slots).words);
}

void
smlm_spawns_open(const smlm_spawns_t *spawns, const smlm_spawned_t *c,
    uint32_t slot)
{
	uint32_t *words = &spawns->words[c->words_at];
	const levels_t l = levels_of(c->slots);
	uint32_t i = slot - c->first;

	for (uint32_t level = 0; level < l.count; level++) {
		words[l.at[level] + i / BITS] |= 1u << (i % BITS);
		i /= BITS;
	}
}

uint32_t
smlm_spawns_take(const smlm_spawns_t *spawns, const smlm_spawned_t *c)
{
	uint32_t *words = &spawns->words[c->words_at], *word;
	const levels_t l = levels_of(c->slots);
	uint32_t i = 0, found;

	for (uint32_t level = l.count; level-- > 0;) {
		word = &words[l.at[level] + i];
		if (*word == 0)
			return (SMLM_SPAWNS_NO_SLOT);
		i = i * BITS + (uint32_t)__builtin_ctz(*word);
	}
	found = c->first + i;
	for (uint32_t level = 0; level < l.count; level++) {
		word = &words[l.at[level] + i / BITS];
#ifndef SMLM_SPAWNS_SEED_TAKEN_TWICE
		/* Seeded fault: without this, two spawns take one slot. */
		*word &= ~(1u << (i % BITS));
#endif
		if (*word != 0)
			break;
		i /= BITS;
	}
	return (found);
}
