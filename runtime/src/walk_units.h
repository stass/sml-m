/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The units of work of a step of a message's walk, which the walk that packs a
 * message and the one that decodes it count alike.  They follow from the codec
 * table and the value alone, so a message takes the same steps wherever its
 * bytes lie.
 */

#ifndef SMLM_WALK_UNITS_H
#define SMLM_WALK_UNITS_H

#include <stdint.h>

#include "smlm_image.h"
#include "smlm_isa.h"

/* The units of a copy of bytes bytes. */
static inline uint32_t
smlm_walk_copy_units(uint32_t bytes)
{
	return ((bytes + SMLM_ISA_WALK_BYTES - 1) / SMLM_ISA_WALK_BYTES);
}

/* smlm_walk_copy_units() of the longest message, as a constant. */
#define	SMLM_WALK_LONGEST_COPY_UNITS					\
	((SMLM_IMAGE_GREATEST_MESSAGE_LIMIT + SMLM_ISA_WALK_BYTES - 1U)	\
	/ SMLM_ISA_WALK_BYTES)

/*
 * The units of a visit that follows a reference or makes an object, and the
 * most of any visit with a copy of bytes of the record.
 */
#define	SMLM_WALK_OBJECT_UNITS	(1U + SMLM_ISA_WALK_OBJECT)
#define	SMLM_WALK_VISIT_UNITS						\
	(SMLM_WALK_OBJECT_UNITS + SMLM_WALK_LONGEST_COPY_UNITS)

static_assert(SMLM_WALK_VISIT_UNITS <= SMLM_ISA_WALK_UNITS,
    "a step pays for any visit");

/*
 * The units of reading the run of table words of an element of slots slots, at
 * most SMLM_ISA_WALK_COLUMNS: no more than those of the longest copy.
 */
static inline uint32_t
smlm_walk_run_units(uint32_t slots)
{
	return ((slots + SMLM_ISA_WALK_RUN - 1) / SMLM_ISA_WALK_RUN);
}

/*
 * How many of the next count elements, count above 0, of slots slots each, a
 * walk with *units left may take by columns.  It takes off their units: for
 * each slot, SMLM_ISA_WALK_PASS for the pass and one more for each few
 * elements.  The seeded fault SMLM_CODEC_SEED_COLUMNS_FREE takes any number of
 * them for nothing.
 */
static inline uint32_t
smlm_walk_paid_elements(uint32_t *units, uint32_t slots, uint32_t count)
{
#ifndef SMLM_CODEC_SEED_COLUMNS_FREE
	uint32_t each = SMLM_ISA_WALK_PASS +
	    (count + SMLM_ISA_WALK_ELEMENTS - 1) / SMLM_ISA_WALK_ELEMENTS;

	if (each * slots > *units) {
		each = *units / slots;
		if (each <= SMLM_ISA_WALK_PASS)
			return (0);
		count = (each - SMLM_ISA_WALK_PASS) * SMLM_ISA_WALK_ELEMENTS;
	}
	*units -= each * slots;
#else
	(void)units;
	(void)slots;
#endif
	return (count);
}

#endif /* !SMLM_WALK_UNITS_H */
