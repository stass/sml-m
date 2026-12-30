/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * How full a heap is, for one who looks at a process from outside.  A source of
 * its own, so that a firmware in which nobody does links nothing of it.
 */

#include <stdint.h>

#define	SMLM_OBJECT_ACCESS

#include "object.h"
#include "object_access.h"

uint32_t
smlm_heap_used(const smlm_objects_t *objects)
{
	return (objects->near[NEAR_HEAP].used);
}

uint32_t
smlm_heap_words(const smlm_objects_t *objects)
{
	return (objects->heap.words);
}
