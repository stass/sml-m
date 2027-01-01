/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The verdict on an image as the host tools give it: the runtime's judging of a whole
 * image (judge.h) in memory from the C library.  smlm-verify prints the verdict
 * (verdict_words.h); smlm refuses an image by it before smlm_load().
 */

#ifndef SMLM_VERDICT_H
#define SMLM_VERDICT_H

#include <stddef.h>
#include <stdint.h>

#include "judge.h"
#include "smlm_isa.h"

/*
 * smlm_judge() of the size bytes at bytes, which are untrusted; SMLM_VERDICT_UNJUDGED
 * is that there was no memory for it.
 */
smlm_verdict_t	image_judge(smlm_isa_role_t role, const smlm_kind_t kinds[],
    uint32_t count, const uint8_t *bytes, size_t size);

#endif /* !SMLM_VERDICT_H */
