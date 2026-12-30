/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The method is Threefry with two words of 32 bits: rounds that add, turn and
 * exclusive-or two words of a counter, with two words of a key added before
 * the first and after every fourth.
 */

#include "chance.h"
#include "smlm_chance.h"

static_assert(SMLM_CHANCE_ROUNDS % SMLM_CHANCE_ROUNDS_A_KEY == 0,
    "a key is added behind the last round");

/* The bits by which each round turns the second word to the left. */
static const uint8_t turns[] = {
	SMLM_CHANCE_ROTATION_0, SMLM_CHANCE_ROTATION_1,
	SMLM_CHANCE_ROTATION_2, SMLM_CHANCE_ROTATION_3,
	SMLM_CHANCE_ROTATION_4, SMLM_CHANCE_ROTATION_5,
	SMLM_CHANCE_ROTATION_6, SMLM_CHANCE_ROTATION_7,
};
static_assert(sizeof(turns) == SMLM_CHANCE_ROTATIONS,
    "every round has its turn");

uint32_t
smlm_chance_draw(uint32_t start, uint32_t app, uint32_t slot,
    uint32_t generation, uint32_t count)
{
	/* The key's words in the order in which they are added next. */
	uint32_t a = start + app, b = slot;
	uint32_t c = a ^ b ^ SMLM_CHANCE_KEY_PARITY;
	uint32_t x = count, y = generation;

	for (uint32_t round = 0;; ) {
		const uint32_t added = a;

		x += a;
		y += b + round / SMLM_CHANCE_ROUNDS_A_KEY;
		if (round == SMLM_CHANCE_ROUNDS)
			return (x);
		a = b;
		b = c;
		c = added;
		do {
#ifndef SMLM_CHANCE_SEED_ANOTHER_TURN
			const uint32_t n = turns[round % SMLM_CHANCE_ROTATIONS];
#else
			/* Seeded fault: one round turns by a bit more. */
			const uint32_t n = turns[round % SMLM_CHANCE_ROTATIONS] +
			    (round == 5);
#endif

			x += y;
			y = (y << n | y >> (32 - n)) ^ x;
		} while (++round % SMLM_CHANCE_ROUNDS_A_KEY != 0);
	}
}
