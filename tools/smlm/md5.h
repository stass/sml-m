/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The MD5 digest of RFC 1321, which a chip's loader makes of its flash.  It finds
 * damage, and is no proof against a person who chooses the bytes.
 */

#ifndef SMLM_MD5_H
#define SMLM_MD5_H

#include <stddef.h>
#include <stdint.h>

/* A digest as text, in small hexadecimal digits with no byte that ends it. */
#define	MD5_TEXT_BYTES	32

void	md5_text(const uint8_t *bytes, size_t count,
    uint8_t text[static MD5_TEXT_BYTES]);

#endif /* !SMLM_MD5_H */
