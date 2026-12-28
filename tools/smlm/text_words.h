/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a program says to the person at the computer, in smlm's words: each text on a
 * line of its own under the name of the process that said it, and ahead of a text what
 * its number tells of the ones that did not arrive.
 */

#ifndef SMLM_TEXT_WORDS_H
#define SMLM_TEXT_WORDS_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "fault_words.h"
#include "project.h"
#include "untrusted_text.h"

/*
 * The texts of one program as they arrive: the number that the next has if none was
 * lost.  It begins all zero, as a program's first text has the number 0.
 */
typedef struct text_count {
	uint64_t	expected;
} text_count_t;

/*
 * What a number told: again says that the program has started anew, since the numbers
 * of one start only grow; lost counts the texts that did not arrive, of that start
 * where it is another.
 */
typedef struct text_news {
	bool		again;
	uint64_t	lost;
} text_news_t;

/*
 * Takes the number that a text has, or with text false the count of all that were said
 * so far.
 */
text_news_t	text_count_take(text_count_t *texts, uint64_t number, bool text);

/* Writes the news in a line for each; nothing where there is none. */
void	text_say_news(FILE *to, text_news_t news);

/*
 * Writes the text in one line, "main: chip 24 C": the name is that of the class of the
 * process in the slot, and has the slot's number where the class has several slots.
 * Without a project, which has the names, it is "process 0: chip 24 C".  cut: the
 * program said more than this.
 */
void	text_say(FILE *to, const fault_image_t *image, const project_t *project,
	    uint32_t slot, untrusted_text_t text, bool cut);

#endif /* !SMLM_TEXT_WORDS_H */
