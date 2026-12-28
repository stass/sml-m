/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The one way by which text that a tool did not make reaches a terminal, a log or a
 * report: a path, a name of a project or an image, what a board says and what a
 * program on it says.  Hosted C; nothing here is part of the runtime.
 */

#ifndef SMLM_UNTRUSTED_TEXT_H
#define SMLM_UNTRUSTED_TEXT_H

#include <stddef.h>
#include <stdio.h>

/*
 * Text of count bytes, of any value.  Only put_untrusted() reads it, so it reaches a
 * stream escaped or not at all.
 */
typedef struct untrusted_text {
	const char	*bytes;
	size_t		 count;
} untrusted_text_t;

/* The text that a zero byte ends. */
untrusted_text_t	untrusted_string(const char *text);

/*
 * Writes text to stream: each character of UTF-8 as itself, but for the backslash,
 * which is "\\", a newline, which is "\n", and those that change a terminal or the
 * reading of a line, or that show nothing: the controls, the bidirectional
 * overrides and the invisible characters.  Each byte of these is "\xHH", as is each
 * byte that belongs to no character.
 */
void	put_untrusted(FILE *stream, untrusted_text_t text);

#endif /* !SMLM_UNTRUSTED_TEXT_H */
