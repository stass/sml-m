/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <inttypes.h>

#include "admission.h"
#include "heap_words.h"
#include "smlm_image.h"

#define	KB	1024

void
shared_heap_read(shared_heap_t *out, const uint8_t *quotas,
    uint32_t class_count)
{
	const smlm_sections_t sections = { .quotas = quotas };
	smlm_class_t class;

	*out = (shared_heap_t){ .sharing = 0 };
	for (uint32_t i = 0; i < class_count; i++) {
		class = smlm_class_at(&sections, i);
		out->processes += class.slots;
		if (class.shares_heap) {
#ifdef SMLM_BOARD_SEED_CLASSES_FOR_SLOTS
			out->sharing++;
#else
			out->sharing += class.slots;
#endif
			out->usual_bytes = class.heap_space_bytes;
		}
	}
	if (out->sharing != 0)
		out->least_bytes = smlm_load_le(quotas +
		    SMLM_IMAGE_APP_QUOTA_LEAST_HEAP_BYTES_OFFSET,
		    SMLM_IMAGE_APP_QUOTA_LEAST_HEAP_BYTES_SIZE);
}

bool
shared_heap_can_be(const shared_heap_t *heap, uint32_t given_bytes)
{
	return (given_bytes >= heap->least_bytes &&
	    given_bytes <= heap->usual_bytes &&
	    given_bytes % SMLM_IMAGE_WORD_BYTES == 0);
}

void
heap_say_bytes(FILE *to, uint32_t bytes)
{
	if (bytes < KB)
		fprintf(to, "%" PRIu32 " bytes", bytes);
	else
		fprintf(to, "%" PRIu32 " KB", bytes / KB);
}

/*
 * The processes that share, as the start of a sentence.  A class may have more
 * slots than processes that run at a time, so a count is a bound.
 */
static void
say_who(FILE *to, const shared_heap_t *heap)
{
	if (heap->processes == 1)
		fputs("Your program", to);
	else if (heap->sharing == heap->processes)
		fprintf(to, "Each of your program's processes (at most %" PRIu32
		    ")", heap->processes);
	else if (heap->sharing == 1)
		fputs("The process that states no heap_space_bytes", to);
	else
		fprintf(to, "Each process that states no heap_space_bytes (at "
		    "most %" PRIu32 ")", heap->sharing);
}

/* Whether a person reads the same of both. */
static bool
reads_the_same(uint32_t a, uint32_t b)
{
	return (a == b || (a >= KB && b >= KB && a / KB == b / KB));
}

void
heap_say_given(FILE *to, const shared_heap_t *heap, uint32_t given_bytes)
{
	const bool one = heap->sharing == 1;

	if (reads_the_same(given_bytes, heap->usual_bytes))
		return;
	say_who(to, heap);
	fputs(" usually gets ", to);
	heap_say_bytes(to, heap->usual_bytes);
	fputs(" for its data, and this board has ", to);
	heap_say_bytes(to, given_bytes);
	fprintf(to, " for %s. If %s ever needs more, it stops: then make it keep "
	    "less at once.\n", one ? "it" : "each", one ? "it" : "one");
}

void
heap_say_unfit(FILE *to, const shared_heap_t *heap)
{
	fputs("This program does not fit on this board, even with only ", to);
	heap_say_bytes(to, heap->least_bytes);
	if (heap->processes == 1)
		fputs(" for its data.", to);
	else if (heap->sharing == heap->processes)
		fprintf(to, " for the data of each of its processes (at most %"
		    PRIu32 ").", heap->processes);
	else
		fputs(" for the data of each process that states no "
		    "heap_space_bytes.", to);
}
