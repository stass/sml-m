/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What words for a person's terminal may hold, whoever made them: for the tests and
 * the fuzz targets of the tools that show them, which decide it apart from the tools.
 */

#ifndef SMLM_SHOWN_WORDS_H
#define SMLM_SHOWN_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/*
 * Whether the count bytes are newlines, printable ASCII and other whole characters of
 * UTF-8, none of them a control, a mark of the direction, a separator or one of the
 * marks beside those that are not seen.
 */
static inline bool
words_are_shown(const char *words, size_t count)
{
	const unsigned char *w = (const unsigned char *)words;
	const unsigned char *const end = w + count;

	while (w < end) {
		const size_t left = (size_t)(end - w);
		const size_t bytes = *w < 0x80 ? 1 : *w < 0xc2 ? 0 : *w < 0xe0 ? 2 :
		    *w < 0xf0 ? 3 : *w < 0xf5 ? 4 : 0;

		if (bytes == 0 || bytes > left || *w == 0x7f ||
		    (*w < 0x20 && *w != '\n'))
			return (false);
		for (size_t i = 1; i < bytes; i++)
			if (w[i] < 0x80 || w[i] > 0xbf)
				return (false);
		if ((w[0] == 0xc2 && w[1] < 0xa0) ||
		    (w[0] == 0xe0 && w[1] < 0xa0) || (w[0] == 0xed && w[1] > 0x9f) ||
		    (w[0] == 0xf0 && w[1] < 0x90) || (w[0] == 0xf4 && w[1] > 0x8f))
			return (false);
		if (bytes == 2 && memcmp(w, "\xd8\x9c", 2) == 0)
			return (false);
		if (bytes == 3 && ((memcmp(w, "\xe2\x80", 2) == 0 &&
		    ((w[2] >= 0x8b && w[2] <= 0x8f) ||
		    (w[2] >= 0xa8 && w[2] <= 0xae))) ||
		    (memcmp(w, "\xe2\x81", 2) == 0 && w[2] >= 0xa0 &&
		    w[2] <= 0xaf) || memcmp(w, "\xef\xbb\xbf", 3) == 0))
			return (false);
		w += bytes;
	}
	return (true);
}

/* The lines among the count bytes. */
static inline size_t
words_lines(const char *words, size_t count)
{
	size_t lines = 0;

	for (size_t i = 0; i < count; i++)
		lines += words[i] == '\n';
	return (lines);
}

#endif /* !SMLM_SHOWN_WORDS_H */
