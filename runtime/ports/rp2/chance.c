/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The chip's source of chance (chance_block.h of each chip), read once.
 *
 * One read holds less chance than it has bits, so a start is made of more than its 32.
 * The reads are the digits of a number in an odd base, of which the lowest 32 bits are
 * kept.  The low half of those tells the least of the reads, so the high one is laid
 * over it.
 * To lay the reads over one another alone would not do: those of an even beat can
 * repeat, and then cancel.
 *
 * A source that stands, or that failed and reads as zeros, gives the same read each
 * time.  That is no answer.
 */

#include <stdbool.h>
#include <stdint.h>

#include "chance.h"
#include "chance_block.h"
#include "rp2.h"

/* Odd, so that no digit is lost, and with ones and zeros all over. */
#define	BASE		0x9e3779b1u

/* Waits for a read from due on, or until late, and returns when it came. */
static uint64_t
await_read(uint64_t due, uint64_t late)
{
	uint64_t now;

	do {
		now = smlm_rp2_now_us();
#ifdef SMLM_RP2_SEED_CHANCE_UNBOUNDED
		/* Seeded fault: a source that never answers holds the start. */
		(void)late;
#else
		if (now >= late)
			break;
#endif
	} while (now < due || !chance_block_ready());
	return (now);
}

uint32_t
smlm_rp2_chance(void)
{
	const uint64_t late = smlm_rp2_now_us() + SMLM_RP2_CHANCE_LIMIT_US;
	uint64_t due = 0;
	uint32_t start = 0, first = 0;
	bool alike = true, in_time = true;

	chance_block_begin();
	for (uint32_t i = 0; i < CHANCE_BLOCK_READS; i++) {
		const uint64_t now = await_read(due, late);
		uint32_t read;

		in_time = now < late;
		if (!in_time)
			break;
		read = chance_block_read(i);
		due = now + CHANCE_BLOCK_APART_US;
		if (i == 0)
			first = read;
		alike = alike && read == first;
		start = start * BASE + read;
	}
	chance_block_end();
	start ^= start >> 16;
#ifdef SMLM_RP2_SEED_CHANCE_UNHEARD
	/* Seeded fault: chance begins alike at each start. */
	return (SMLM_RP2_CHANCE_STATED);
#endif
	return (alike || !in_time ? SMLM_RP2_CHANCE_STATED : start);
}
