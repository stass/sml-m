/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The escaping funnel (untrusted_text.h). */

#include <stdbool.h>
#include <stdint.h>

#include "untrusted_text.h"

typedef struct range {
	uint32_t	first;
	uint32_t	last;
} range_t;

/*
 * The characters that are not shown, in rising order: the controls, and of Unicode 17.0
 * those with the property Default_Ignorable_Code_Point, the separators of lines
 * and paragraphs, and the marks of an interlinear annotation.  Left out are U+FE0E and
 * U+FE0F, which give the character before them its plain or its colored shape.
 */
static const range_t	hidden[] = {
	{ 0x0000, 0x001f }, { 0x007f, 0x009f }, { 0x00ad, 0x00ad },
	{ 0x034f, 0x034f }, { 0x061c, 0x061c }, { 0x115f, 0x1160 },
	{ 0x17b4, 0x17b5 }, { 0x180b, 0x180f }, { 0x200b, 0x200f },
	{ 0x2028, 0x202e }, { 0x2060, 0x206f }, { 0x3164, 0x3164 },
	{ 0xfe00, 0xfe0d }, { 0xfeff, 0xfeff }, { 0xffa0, 0xffa0 },
	{ 0xfff0, 0xfffb }, { 0x1bca0, 0x1bca3 }, { 0x1d173, 0x1d17a },
	{ 0xe0000, 0xe0fff },
};

static bool
is_hidden(uint32_t character)
{
#ifndef SMLM_TEXT_SEED_SHOWS_HIDDEN
	for (size_t i = 0; i < sizeof(hidden) / sizeof(hidden[0]); i++)
		if (character >= hidden[i].first && character <= hidden[i].last)
			return (true);
	return (false);
#else
	/* Seeded fault: only the controls are escaped. */
	return (character <= hidden[0].last || character == 0x7f);
#endif
}

/*
 * The bytes of the character that begins the count bytes at p, one at least, with the
 * character in *out; 0 where none does: a part of one, one spelled longer than it
 * needs, half of a surrogate pair, or one past the last that there is.
 */
static size_t
read_character(const uint8_t *p, size_t count, uint32_t *out)
{
	/* The first character that needs as many bytes as the place says. */
	static const uint32_t least[] = { 0, 0, 0x80, 0x800, 0x10000 };
	const size_t bytes = p[0] < 0x80 ? 1 : (p[0] & 0xe0) == 0xc0 ? 2 :
	    (p[0] & 0xf0) == 0xe0 ? 3 : (p[0] & 0xf8) == 0xf0 ? 4 : 0;
	uint32_t character;

	if (bytes == 0 || bytes > count)
		return (0);
	character = bytes == 1 ? p[0] : p[0] & (0xffu >> (bytes + 1));
	for (size_t i = 1; i < bytes; i++) {
		if ((p[i] & 0xc0) != 0x80)
			return (0);
		character = character << 6 | (p[i] & 0x3f);
	}
	*out = character;
	return (character < least[bytes] || character > 0x10ffff ||
	    (character >= 0xd800 && character <= 0xdfff) ? 0 : bytes);
}

untrusted_text_t
untrusted_string(const char *text)
{
	return ((untrusted_text_t){ text, text_length(text) });
}

/* Writes the byte as "\xHH". */
static void
escape(sink_t to, uint8_t byte)
{
	static const char digits[] = "0123456789abcdef";
	const char escaped[] = { '\\', 'x', digits[byte >> 4],
	    digits[byte & 0xf] };

	to.take(to.context, escaped, sizeof(escaped));
}

void
sink_untrusted(sink_t to, untrusted_text_t text)
{
	const uint8_t *const p = (const uint8_t *)text.bytes;
	uint32_t character;
	size_t bytes;

	for (size_t at = 0; at < text.count; at += bytes == 0 ? 1 : bytes) {
		bytes = read_character(p + at, text.count - at, &character);
		if (p[at] == '\\') {
			sink_text(to, "\\\\");
		} else if (p[at] == '\n') {
			sink_text(to, "\\n");
		} else if (bytes == 0) {
			escape(to, p[at]);
		} else if (is_hidden(character)) {
			for (size_t i = 0; i < bytes; i++)
				escape(to, p[at + i]);
		} else {
			to.take(to.context, text.bytes + at, bytes);
		}
	}
}
