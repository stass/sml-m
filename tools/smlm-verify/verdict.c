/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The verdict on an image in memory from the C library (verdict.h). */

#include <stdlib.h>

#include "smlmicro.h"
#include "verdict.h"

smlm_verdict_t
image_judge(smlm_isa_role_t role, const smlm_kind_t kinds[], uint32_t count,
    const uint8_t *bytes, size_t size)
{
	const size_t scratch_bytes = SMLM_VERIFY_SCRATCH_BYTES(size);
	smlm_verdict_t v = { .kind = SMLM_VERDICT_UNJUDGED };
	void *scratch;

	scratch = malloc(scratch_bytes);
	if (scratch != NULL)
		v = smlm_judge(role, kinds, count, bytes, size, scratch,
		    scratch_bytes);
	free(scratch);
	return (v);
}
