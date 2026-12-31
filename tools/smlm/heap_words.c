/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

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
heap_say_bytes(sink_t to, uint32_t bytes)
{
	sink_number(to, bytes < KB ? bytes : bytes / KB);
	sink_text(to, bytes < KB ? " bytes" : " KB");
}

void
heap_say_unfit(sink_t to, const shared_heap_t *heap)
{
	sink_text(to, "This program does not fit on this board, even with only ");
	heap_say_bytes(to, heap->least_bytes);
	if (heap->processes == 1)
		sink_text(to, " for its data.");
	else if (heap->sharing == heap->processes)
		sink_numbered(to, " for the data of each of its processes (at "
		    "most ", heap->processes, ").");
	else
		sink_text(to, " for the data of each process that states no "
		    "heap_space_bytes.");
}
