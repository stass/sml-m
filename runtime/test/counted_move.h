/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The move of bytes that a test counts, which a source built with this header in
 * front of it makes in place of the compiler's.
 */

#ifndef SMLM_COUNTED_MOVE_H
#define SMLM_COUNTED_MOVE_H

#include <stddef.h>

void	*smlm_counted_move(void *to, const void *from, size_t bytes);

#define	__builtin_memmove	smlm_counted_move

#endif /* !SMLM_COUNTED_MOVE_H */
