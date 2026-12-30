/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The quota section of a class that has a need of each kind of the sample
 * devices, for a test that admits code whose instructions name a need.
 */

#ifndef NEEDS_QUOTAS_H
#define NEEDS_QUOTAS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "least_quotas.h"
#include "sample_devices.h"
#include "smlm_image.h"

/* The section, of one-byte names. */
#define	QUOTAS_WITH_NEEDS						\
	(SMLM_IMAGE_APP_QUOTA_SIZE + SMLM_IMAGE_PROCESS_CLASS_SIZE +	\
	    SAMPLE_KINDS * (SMLM_IMAGE_PROCESS_NEED_SIZE + 1))

/*
 * Writes that section to out and returns its size.  The stack of the class
 * holds any frame, and its process no more than the figures admission reads.
 */
static inline size_t
quotas_with_needs(uint8_t out[QUOTAS_WITH_NEEDS])
{
	uint8_t *class = out + SMLM_IMAGE_APP_QUOTA_SIZE;
	uint8_t *need = class + SMLM_IMAGE_PROCESS_CLASS_SIZE;

	memset(out, 0, QUOTAS_WITH_NEEDS);
	memcpy(out, smlm_least_quotas, sizeof(smlm_least_quotas));
	class[SMLM_IMAGE_PROCESS_CLASS_STACK_BYTES_OFFSET + 2] = 0x10;
	class[SMLM_IMAGE_PROCESS_CLASS_HEAP_SPACE_BYTES_OFFSET] = 64;
	class[SMLM_IMAGE_PROCESS_CLASS_START_OFFSET] = 1;
	class[SMLM_IMAGE_PROCESS_CLASS_SLOTS_OFFSET] = 1;
	class[SMLM_IMAGE_PROCESS_CLASS_MEMORY_OFFSET] =
	    SMLM_IMAGE_PROCESS_MEMORY_NORMAL;
	class[SMLM_IMAGE_PROCESS_CLASS_NEEDS_OFFSET] = SAMPLE_KINDS;
	for (uint8_t i = 0; i < SAMPLE_KINDS; i++) {
		memcpy(need + SMLM_IMAGE_PROCESS_NEED_KIND_OFFSET,
		    sample_kinds[i].identification, SMLM_KIND_IDENTIFICATION);
		need[SMLM_IMAGE_PROCESS_NEED_NAME_END_OFFSET] = i + 1;
		need += SMLM_IMAGE_PROCESS_NEED_SIZE;
	}
	for (uint8_t i = 0; i < SAMPLE_KINDS; i++)
		need[i] = 'a' + i;
	return (QUOTAS_WITH_NEEDS);
}

#endif
