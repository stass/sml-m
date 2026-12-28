/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Which kinds of device an image names, for a port that has to know them before
 * there is an engine to load it: the needs as a load reads them, by the load's
 * own readers.  So what a load binds for a need of the image is a device of one of
 * these kinds, as long as the bytes are the same, and an image that they refuse
 * is refused by the load.
 */

#ifndef SMLM_IMAGE_KINDS_H
#define SMLM_IMAGE_KINDS_H

#include <stdint.h>

#include "smlmicro.h"

/* The kinds that a set has room for. */
#define	SMLM_IMAGE_KINDS_MAX	32

/*
 * The kinds of the count at kinds, at most SMLM_IMAGE_KINDS_MAX, that image names:
 * bit i for the one at place i.  None for a refused image, and for null bytes.
 */
uint32_t	smlm_image_kinds(const smlm_image_t *image,
    const smlm_kind_t kinds[], uint32_t count);

#endif /* !SMLM_IMAGE_KINDS_H */
