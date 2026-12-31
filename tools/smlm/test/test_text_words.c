/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The words for what a program says (text_words.h), and the funnel that they and all
 * other text of others go through (untrusted_text.h).
 */

#define	_XOPEN_SOURCE	700

#include <stdio.h>
#include <string.h>

#include "file_sink.h"
#include "heap_image.h"
#include "shown_words.h"
#include "text_words.h"
#include "unit.h"

static char	words[4096];

/* A file for words, in memory, that take() reads. */
static FILE *
words_open(void)
{
	memset(words, 0, sizeof(words));
	return (fmemopen(words, sizeof(words), "w"));
}

static bool
says(const char *want)
{
	if (strcmp(words, want) == 0)
		return (true);
	fprintf(stderr, "said: %s\n", words);
	return (false);
}

/* What the funnel makes of the count bytes, in words. */
static void
put(const char *bytes, size_t count)
{
	FILE *const f = words_open();

	if (f == NULL)
		return;
	put_untrusted(f, (untrusted_text_t){ bytes, count });
	fclose(f);
}

#define	PUTS(text, want)						\
	(put(text, sizeof(text) - 1), says(want))

/* A character of one's own language is shown, and what works on the terminal is not. */
static void
test_funnel(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, PUTS("chip 24 C ~{\"", "chip 24 C ~{\""));
	SMLM_CHECK(unit, PUTS("caf\xc3\xa9 \xe2\x82\xac \xe6\xb8\xa9\xe5\xba\xa6 "
	    "\xf0\x9f\x8c\xa1\xef\xb8\x8f", "caf\xc3\xa9 \xe2\x82\xac "
	    "\xe6\xb8\xa9\xe5\xba\xa6 \xf0\x9f\x8c\xa1\xef\xb8\x8f"));
	SMLM_CHECK(unit, PUTS("a\nb\\n\t\r\x7f", "a\\nb\\\\n\\x09\\x0d\\x7f"));
	SMLM_CHECK(unit, PUTS("a\0b", "a\\x00b"));
	SMLM_CHECK(unit, PUTS("\x1b[2J \xc2\x9b" "2J", "\\x1b[2J \\xc2\\x9b2J"));
	/* Overrides, a space of no width, a separator, a mark of order, a tag. */
	SMLM_CHECK(unit, PUTS("\xe2\x80\xae \xe2\x81\xa6 \xe2\x80\x8b "
	    "\xe2\x80\xa8 \xef\xbb\xbf \xf3\xa0\x81\x81", "\\xe2\\x80\\xae "
	    "\\xe2\\x81\\xa6 \\xe2\\x80\\x8b \\xe2\\x80\\xa8 \\xef\\xbb\\xbf "
	    "\\xf3\\xa0\\x81\\x81"));
	/* A mark of the direction, a soft hyphen, a filler, a mark of a note. */
	SMLM_CHECK(unit, PUTS("\xd8\x9c \xc2\xad \xe3\x85\xa4 \xef\xbf\xb9",
	    "\\xd8\\x9c \\xc2\\xad \\xe3\\x85\\xa4 \\xef\\xbf\\xb9"));
	/* No characters: a stray byte, one cut short, one too long, a surrogate. */
	SMLM_CHECK(unit, PUTS("\x80 \xe2\x82", "\\x80 \\xe2\\x82"));
	SMLM_CHECK(unit, PUTS("\xc0\xaf \xe0\x80\xaf", "\\xc0\\xaf "
	    "\\xe0\\x80\\xaf"));
	SMLM_CHECK(unit, PUTS("\xed\xa0\x80 \xf4\x90\x80\x80 \xff",
	    "\\xed\\xa0\\x80 \\xf4\\x90\\x80\\x80 \\xff"));
}

/* Every character and every pair of bytes, by a judge that is not the funnel's. */
static void
test_funnel_everywhere(smlm_unit_t *unit)
{
	size_t themselves = 0;

	for (unsigned i = 0; i < 0x10000; i++) {
		const char pair[2] = { (char)(i >> 8), (char)i };
		const unsigned high = i >> 12, middle = i >> 6 & 0x3f;
		const char three[3] = { (char)(0xe0 | high),
		    (char)(0x80 | middle), (char)(0x80 | (i & 0x3f)) };

		put(pair, sizeof(pair));
		SMLM_CHECK(unit, words_are_shown(words, strlen(words)) &&
		    words_lines(words, strlen(words)) == 0);
		put(three, sizeof(three));
		SMLM_CHECK(unit, words_are_shown(words, strlen(words)));
		themselves += memcmp(words, three, sizeof(three)) == 0;
	}
	/* Of those with three bytes only the surrogates and some marks are not. */
	SMLM_CHECK(unit, themselves > 0x10000 - 0x800 - 0x800 - 100);
}

/* A number tells once what is missing ahead of it, or that another start is heard. */
static void
test_count(smlm_unit_t *unit)
{
	static const struct {
		uint64_t	number;
		bool		text;
		text_news_t	news;
	} heard[] = {
		{ 0, false, { false, 0 } }, { 0, true, { false, 0 } },
		{ 1, true, { false, 0 } }, { 5, true, { false, 3 } },
		{ 6, false, { false, 0 } }, { 9, false, { false, 3 } },
		{ 9, false, { false, 0 } }, { 9, true, { false, 0 } },
		{ 9, true, { true, 9 } }, { 0, false, { true, 0 } },
		{ 0, true, { false, 0 } },
		{ UINT64_MAX, true, { false, UINT64_MAX - 1 } },
		{ UINT64_MAX, true, { false, 0 } }, { 2, true, { true, 2 } },
	};
	text_count_t texts = { 0 };
	text_news_t news;

	for (size_t i = 0; i < sizeof(heard) / sizeof(heard[0]); i++) {
		news = text_count_take(&texts, heard[i].number, heard[i].text);
		SMLM_CHECK(unit, news.again == heard[i].news.again);
		SMLM_CHECK(unit, news.lost == heard[i].news.lost);
	}
}

static bool
news_says(text_news_t news, const char *want)
{
	FILE *const f = words_open();

	if (f == NULL)
		return (false);
	text_say_news(f, news);
	fclose(f);
	return (says(want));
}

static void
test_news(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, news_says((text_news_t){ false, 0 }, ""));
	SMLM_CHECK(unit, news_says((text_news_t){ false, 1 }, "1 line that the "
	    "program said is missing here.\n"));
	SMLM_CHECK(unit, news_says((text_news_t){ true, 12 }, "The program started "
	    "again.\n12 lines that the program said are missing here.\n"));
}

/*
 * Three classes of which the second is spawned, so its slots follow those of the third,
 * and a name that no compiler gives.
 */
static project_class_t	classes[] = {
	{ .slots = 1, .name_untrusted = "main" },
	{ .slots = 2, .name_untrusted = "flash" },
	{ .slots = 2, .name_untrusted = "wor\x1bker" },
};
static const project_t	project = { .classes = classes, .class_count = 3 };

static bool
text_says(const project_t *named, uint32_t slot, const char *text, size_t count,
    bool cut, const char *want)
{
	static heap_image_t image;
	const fault_image_t *const faults = heap_image_lay(&image, 0, 0,
	    (const heap_class_t[]){ { 1, 64 }, { 2, 64 }, { 2, 64 } }, 3);
	FILE *const f = words_open();

	heap_image_start(&image, 0, 1);
	heap_image_start(&image, 2, 2);
	if (f == NULL)
		return (false);
	text_say(f, faults, named, slot, (untrusted_text_t){ text, count }, cut);
	fclose(f);
	return (says(want));
}

#define	TEXT_SAYS(slot, text, want)					\
	text_says(&project, slot, text, sizeof(text) - 1, false, want)

static void
test_speakers(smlm_unit_t *unit)
{
	static const char forged[] = "24 C\nflash 3: on\r\x1b[2K"
	    "\xe2\x80\xaeThe program started again.";

	SMLM_CHECK(unit, TEXT_SAYS(0, "chip 24 C", "main: chip 24 C\n"));
	SMLM_CHECK(unit, TEXT_SAYS(0, "", "main: \n"));
	SMLM_CHECK(unit, TEXT_SAYS(1, "a", "wor\\x1bker 1: a\n"));
	SMLM_CHECK(unit, TEXT_SAYS(2, "a", "wor\\x1bker 2: a\n"));
	SMLM_CHECK(unit, TEXT_SAYS(3, "a", "flash 3: a\n"));
	SMLM_CHECK(unit, TEXT_SAYS(4, "a", "flash 4: a\n"));
	SMLM_CHECK(unit, TEXT_SAYS(5, "a", "process 5: a\n"));
	SMLM_CHECK(unit, TEXT_SAYS(UINT32_MAX, "a", "process 4294967295: a\n"));
	/* The same speaker is named again: no line is without its name. */
	SMLM_CHECK(unit, TEXT_SAYS(0, "a", "main: a\n"));
	SMLM_CHECK(unit, TEXT_SAYS(0, "main: b", "main: main: b\n"));
	SMLM_CHECK(unit, TEXT_SAYS(0, forged, "main: 24 C\\nflash 3: on\\x0d"
	    "\\x1b[2K\\xe2\\x80\\xaeThe program started again.\n"));
	SMLM_CHECK(unit, text_says(&project, 0, "a", 1, true, "main: a [cut]\n"));
	SMLM_CHECK(unit, text_says(NULL, 3, "a", 1, false, "process 3: a\n"));
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_funnel),
	SMLM_UNIT_CASE(test_funnel_everywhere),
	SMLM_UNIT_CASE(test_count),
	SMLM_UNIT_CASE(test_news),
	SMLM_UNIT_CASE(test_speakers),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
