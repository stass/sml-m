/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start of chance (chance.c) with a source that the test plays: one that answers,
 * one that never does, one that stops in the midst, and one that stands.  Each must
 * leave the source off and return within the limit.
 */

#include <stdio.h>
#include <stdlib.h>

#include "chance.h"
#include "chance_block.h"
#include "rp2.h"

/* The source: what its reads follow from, and how many it gives. */
static uint32_t noise;
static uint32_t gives;
static bool stands;

static uint64_t now, began, last;
/* A time that an interrupt takes once, in the midst of the reads. */
static uint64_t held;
static uint32_t reads;
static bool on;

static void
need(bool holds, const char *what)
{
	if (holds)
		return;
	printf("%s\n", what);
	exit(1);
}

uint64_t
smlm_rp2_now_us(void)
{
	now++;
	if (reads == CHANCE_BLOCK_READS / 2) {
		now += held;
		held = 0;
	}
	need(now <= began + SMLM_RP2_CHANCE_LIMIT_US + 2,
	    "a wait past the limit");
	return (now);
}

void
chance_block_begin(void)
{
	on = true;
	reads = 0;
}

bool
chance_block_ready(void)
{
	need(on, "a source that is off is asked");
	return (reads < gives);
}

uint32_t
chance_block_read(uint32_t number)
{
	need(number == reads, "a read out of its turn");
	need(number == 0 || now >= last + CHANCE_BLOCK_APART_US,
	    "two reads too close");
	last = now;
	reads++;
	if (stands)
		return (1);
	noise = noise * 1103515245u + 12345u;
	return (noise >> 16 & 1u);
}

void
chance_block_end(void)
{
	on = false;
}

static uint32_t
start_of(uint32_t from, uint32_t count, bool alike)
{
	uint32_t start;

	noise = from;
	gives = count;
	stands = alike;
	began = now;
	start = smlm_rp2_chance();
	need(!on, "the source is left on");
	return (start);
}

int
main(void)
{
	const uint32_t one = start_of(1, UINT32_MAX, false);

	need(one != SMLM_RP2_CHANCE_STATED,
	    "the source answered and was not heard");
	need(reads == CHANCE_BLOCK_READS, "not every read was taken");
	need(start_of(2, UINT32_MAX, false) != one,
	    "two answers give one start");
	need(start_of(1, UINT32_MAX, false) == one,
	    "one answer gives two starts");
	held = 200;
	need(start_of(1, UINT32_MAX, false) == one,
	    "an interrupt among the reads changes the start");
	need(start_of(1, 0, false) == SMLM_RP2_CHANCE_STATED,
	    "a source that never answers gives a start");
	need(start_of(1, CHANCE_BLOCK_READS - 1, false) ==
	    SMLM_RP2_CHANCE_STATED, "a source that stopped gives a start");
	need(start_of(1, UINT32_MAX, true) == SMLM_RP2_CHANCE_STATED,
	    "a source that stands gives a start");
	return (0);
}
