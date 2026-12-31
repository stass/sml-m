/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Where the words of the tools go, for those that are said without a C library too:
 * a terminal's stream (file_sink.h), or whatever else the caller has.  Text that a
 * tool did not make goes there only by sink_untrusted() (untrusted_text.h).
 * Freestanding.
 */

#ifndef SMLM_SINK_H
#define SMLM_SINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * take has the next count bytes, one at least, which are the caller's after it.  No
 * character of UTF-8 is parted between two calls, nor is an escaped byte.
 */
typedef struct sink {
	void	(*take)(void *context, const char *bytes, size_t count);
	void	*context;
} sink_t;

/* Writes text, which is a tool's own words. */
void	sink_text(sink_t to, const char *text);

/* Writes number in decimal digits, alone or between two texts of the tool's own. */
void	sink_number(sink_t to, uint64_t number);
void	sink_numbered(sink_t to, const char *before, uint64_t number,
	    const char *after);

/* What the words are chosen by, each text ended by a zero byte. */
size_t	text_length(const char *text);
bool	same_text(const char *a, const char *b);
bool	starts_with(const char *text, const char *start);

/* The first c in text, or NULL. */
const char *find_character(const char *text, char c);

#endif /* !SMLM_SINK_H */
