/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The classes of an app that its program spawns processes of, and which slots
 * of them can be taken: those that hold no live process, are not retired and
 * are not taken by a pending spawn.
 *
 * The slots of a class are a tree of bits, 32 to a word: a bit of the lowest
 * level is set where its slot can be taken, and a bit of a higher one where a
 * bit of the word below it is.  The one word of the highest level leads to the
 * lowest slot, so finding it, taking it and giving it back each touch one word
 * of a level, of SMLM_SPAWNS_LEVELS at most, however many slots the class has.
 *
 * SMLM_SPAWNS_SEED_TAKEN_TWICE plants a fault that the tests must catch.
 */

#ifndef SMLM_SPAWNS_H
#define SMLM_SPAWNS_H

#include <stddef.h>
#include <stdint.h>

/* Enough for the slots of any class, whose count is an unsigned 16-bit number. */
#define	SMLM_SPAWNS_LEVELS	4u

/* No slot has this number. */
#define	SMLM_SPAWNS_NO_SLOT	UINT32_MAX

/*
 * A class that the program spawns: the number of its first slot and the count
 * of its slots, the descriptor of its argument, and where its words start among
 * those of the app's classes.  A class that starts with the app has no slots
 * here.
 */
typedef struct smlm_spawned smlm_spawned_t;

struct smlm_spawned {
	uint32_t	first;
	uint32_t	slots;
	uint32_t	descriptor;
	uint32_t	words_at;
};

/*
 * The classes of an app by their numbers in its image, count of them, or none
 * where its program spawns none of them; and the words of their trees.
 */
typedef struct smlm_spawns smlm_spawns_t;

struct smlm_spawns {
	smlm_spawned_t	*classes;
	uint32_t	*words;
	uint32_t	 count;
};

/* The words of the tree of a class of slots slots, at least one. */
uint32_t	smlm_spawns_words(uint32_t slots);

/* The class that word, any word of a program, names if it can be spawned. */
static inline const smlm_spawned_t *
smlm_spawns_class(const smlm_spawns_t *spawns, uint32_t word)
{
	if (word >= spawns->count || spawns->classes[word].slots == 0)
		return (NULL);
	return (&spawns->classes[word]);
}

/* Lets slot, one of class c's, be taken. */
void		smlm_spawns_open(const smlm_spawns_t *spawns,
    const smlm_spawned_t *c, uint32_t slot);

/*
 * Takes the lowest slot of class c that can be taken and returns its number, or
 * SMLM_SPAWNS_NO_SLOT, changing nothing, where none can.
 */
uint32_t	smlm_spawns_take(const smlm_spawns_t *spawns,
    const smlm_spawned_t *c);

#endif /* !SMLM_SPAWNS_H */
