/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The callers of the code whose fault ended a process: callers.h.
 */

#include <stdint.h>

#include "callers.h"
#include "frame.h"

uint32_t
smlm_callers_count(const smlm_callers_t *callers)
{
	uint32_t count = 0;

	while (count < SMLM_HEALTH_CALLERS && callers->places[count] != 0)
		count++;
	return (count);
}

/*
 * Each frame but the first of a stack has its record in the word before it, and
 * the record says how far down its caller's frame starts: so the base falls at
 * every turn, and the walk ends with the stack whatever a record says.
 */
void
smlm_callers_read(smlm_callers_t *callers, const uint32_t *stack,
    uint32_t from)
{
	uint32_t count = smlm_callers_count(callers);
	smlm_frame_record_t record;

#ifdef SMLM_CALLERS_SEED_COUNTED_ANEW
	/* Seeded fault: a unit writes over what the one before it found. */
	count = 0;
#endif
	while (callers->base > from) {
		record = smlm_frame_record_read(stack[callers->base - 1]);
		if (count == SMLM_HEALTH_CALLERS ||
		    record.slot >= callers->base) {
			callers->base = 0;
			return;
		}
		callers->base -= 1 + record.slot;
		if (count == 0 || callers->places[count - 1] != record.pc)
			callers->places[count++] = record.pc;
	}
}
