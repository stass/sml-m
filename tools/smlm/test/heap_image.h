/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The quota section of an image for the tests of what smlm says of heaps: its
 * classes with their slots and heaps, and all else zero.
 */

#ifndef SMLM_TEST_HEAP_IMAGE_H
#define SMLM_TEST_HEAP_IMAGE_H

#include <stdint.h>
#include <string.h>

#include "fault_words.h"
#include "smlm_image.h"

#define	HEAP_CLASSES	3

/* A class; heap_bytes is 0 for one that shares the app's heap. */
typedef struct heap_class {
	uint32_t	slots;
	uint32_t	heap_bytes;
} heap_class_t;

typedef struct heap_image {
	uint8_t		quotas[SMLM_IMAGE_APP_QUOTA_SIZE +
			    HEAP_CLASSES * SMLM_IMAGE_PROCESS_CLASS_SIZE];
	fault_image_t	faults;
} heap_image_t;

static inline void
heap_image_put(uint8_t *at, uint32_t value, size_t count)
{
	for (size_t i = 0; i < count; i++)
		at[i] = (uint8_t)(value >> 8 * i);
}

/* Lays it out, with the two sizes of the shared heap, and has smlm read it. */
static inline const fault_image_t *
heap_image_lay(heap_image_t *image, uint32_t usual, uint32_t least,
    const heap_class_t *classes, uint32_t count)
{
	uint8_t *at = image->quotas;

	memset(image, 0, sizeof(*image));
	heap_image_put(at + SMLM_IMAGE_APP_QUOTA_SHARED_HEAP_BYTES_OFFSET, usual,
	    SMLM_IMAGE_APP_QUOTA_SHARED_HEAP_BYTES_SIZE);
	heap_image_put(at + SMLM_IMAGE_APP_QUOTA_LEAST_HEAP_BYTES_OFFSET, least,
	    SMLM_IMAGE_APP_QUOTA_LEAST_HEAP_BYTES_SIZE);
	at += SMLM_IMAGE_APP_QUOTA_SIZE;
	for (uint32_t i = 0; i < count; i++) {
		heap_image_put(at + SMLM_IMAGE_PROCESS_CLASS_SLOTS_OFFSET,
		    classes[i].slots, SMLM_IMAGE_PROCESS_CLASS_SLOTS_SIZE);
		heap_image_put(at +
		    SMLM_IMAGE_PROCESS_CLASS_HEAP_SPACE_BYTES_OFFSET,
		    classes[i].heap_bytes, SMLM_IMAGE_WORD_BYTES);
		at += SMLM_IMAGE_PROCESS_CLASS_SIZE;
	}
	image->faults = (fault_image_t){ .has_debug = false,
	    .quotas = image->quotas, .class_count = count };
	shared_heap_read(&image->faults.heap, image->quotas, count);
	return (&image->faults);
}

/* Has the slots of the class start with the app, where the others are spawned. */
static inline void
heap_image_start(heap_image_t *image, uint32_t class_number, uint32_t slots)
{
	heap_image_put(image->quotas + SMLM_IMAGE_APP_QUOTA_SIZE +
	    (size_t)class_number * SMLM_IMAGE_PROCESS_CLASS_SIZE +
	    SMLM_IMAGE_PROCESS_CLASS_START_OFFSET, slots,
	    SMLM_IMAGE_PROCESS_CLASS_START_SIZE);
}

#endif /* !SMLM_TEST_HEAP_IMAGE_H */
