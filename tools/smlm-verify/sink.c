/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The words' way out, and what they are chosen by (sink.h). */

#include "sink.h"

void
sink_text(sink_t to, const char *text)
{
	const size_t count = text_length(text);

	if (count > 0)
		to.take(to.context, text, count);
}

void
sink_number(sink_t to, uint64_t number)
{
	char digits[20];	/* those of UINT64_MAX */
	size_t first = sizeof(digits);

	do {
		digits[--first] = (char)('0' + number % 10);
		number /= 10;
	} while (number > 0);
	to.take(to.context, digits + first, sizeof(digits) - first);
}

void
sink_numbered(sink_t to, const char *before, uint64_t number, const char *after)
{
	sink_text(to, before);
	sink_number(to, number);
	sink_text(to, after);
}

void
sink_about(sink_t to, sink_source_t source, uint32_t line)
{
	if (to.about != NULL)
		to.about(to.context, source, line);
}

size_t
text_length(const char *text)
{
	size_t length = 0;

	while (text[length] != '\0')
		length++;
	return (length);
}

bool
same_text(const char *a, const char *b)
{
	return (starts_with(a, b) && text_length(a) == text_length(b));
}

bool
starts_with(const char *text, const char *start)
{
	while (*start != '\0')
		if (*text++ != *start++)
			return (false);
	return (true);
}

const char *
find_character(const char *text, char c)
{
	for (; *text != '\0'; text++)
		if (*text == c)
			return (text);
	return (NULL);
}
