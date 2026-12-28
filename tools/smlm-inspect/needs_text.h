/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The needs of an image as text: each device that a class's process is
 * handed, and each setting of the app, with what it asks the board for.
 *
 * The section is untrusted input.  Every part of it is taken from what is left
 * of the section, each byte of a part once or twice and never one outside it.
 */

#ifndef SMLM_NEEDS_TEXT_H
#define SMLM_NEEDS_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/*
 * The section on needs, quotas and process classes, with what the image's
 * header says of it: the count of classes, and whether the section states a text
 * queue and counts settings.
 */
typedef struct needs_section needs_section_t;

struct needs_section {
	const uint8_t	*bytes;
	size_t		 size;
	uint32_t	 class_count;
	bool		 speaks;
	bool		 settings;
};

/*
 * Reads the needs of the section and returns true, or returns false with *what
 * the part that the section is too short for or that is not laid out as that
 * part is.  It writes the text to out as it reads, and none when out is NULL,
 * so a caller that wants no part of a refused section's text reads it once
 * without out first.  A section without needs has no text but the line of the
 * app's text queue, where it states one.
 *
 * The kinds and the names are the image's bytes: a kind is shown in hex, as is
 * the string of a request, and a name in quotes and escaped.
 */
bool	needs_text(const needs_section_t *section, FILE *out,
	    const char **what);

#endif
