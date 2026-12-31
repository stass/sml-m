/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What a program says (text_words.h). */

#include <inttypes.h>

#include "admission.h"
#include "file_sink.h"
#include "text_words.h"

text_news_t
text_count_take(text_count_t *texts, uint64_t number, bool text)
{
	text_news_t news = { .again = number < texts->expected };

#ifdef SMLM_TEXT_SEED_FALL_UNSEEN
	/* Seeded fault: a number that falls is taken for the next one. */
	if (news.again)
		return (texts->expected = number + text, (text_news_t){ 0 });
#endif
	if (news.again)
		texts->expected = 0;
	news.lost = number - texts->expected;
	/* No program comes to the last number, but a board can say it. */
	texts->expected = number + (text && number != UINT64_MAX);
#ifdef SMLM_TEXT_SEED_LOSS_UNSAID
	news.lost = 0;
#endif
	return (news);
}

void
text_say_news(FILE *to, text_news_t news)
{
	if (news.again)
		fputs("The program started again.\n", to);
	if (news.lost == 1)
		fputs("1 line that the program said is missing here.\n", to);
	else if (news.lost > 1)
		fprintf(to, "%" PRIu64 " lines that the program said are missing "
		    "here.\n", news.lost);
}

/*
 * The class of the process slot, and in *several whether it has more than one, or the
 * count of the classes for a slot that the image has not.  The slots of the classes that
 * start with the app are numbered first, each in the order of the table, and those of
 * the others follow in the same way.
 */
static uint32_t
class_of(const fault_image_t *image, uint32_t slot, bool *several)
{
	const smlm_sections_t sections = { .quotas = image->quotas };
	const uint32_t count = image->class_count;

#ifndef SMLM_TEXT_SEED_TABLE_ORDER
	for (uint32_t i = 0; i < 2 * count; i++) {
		const smlm_class_t c = smlm_class_at(&sections, i % count);

		if ((c.start != 0) != (i < count))
			continue;
#else
	/* Seeded fault: a slot is counted in the order of the table alone. */
	for (uint32_t i = 0; i < count; i++) {
		const smlm_class_t c = smlm_class_at(&sections, i);

#endif
		if (slot < c.slots) {
			*several = c.slots > 1;
			return (i % count);
		}
		slot -= c.slots;
	}
	return (count);
}

/* The name of whoever is in the slot. */
static void
say_speaker(FILE *to, const fault_image_t *image, const project_t *project,
    uint32_t slot)
{
	bool several = false;
	const uint32_t number = class_of(image, slot, &several);

	if (project == NULL || number >= image->class_count ||
	    number >= project->class_count) {
		fprintf(to, "process %" PRIu32, slot);
		return;
	}
	put_untrusted(to, untrusted_string(project->classes[number].name_untrusted));
	if (several)
		fprintf(to, " %" PRIu32, slot);
}

void
text_say(FILE *to, const fault_image_t *image, const project_t *project,
    uint32_t slot, untrusted_text_t text, bool cut)
{
#ifdef SMLM_TEXT_SEED_LABEL_AT_CHANGE
	/* Seeded fault: a speaker is named only where it is not the one before. */
	static uint32_t last = UINT32_MAX;

	if (slot != last) {
		say_speaker(to, image, project, slot);
		fputs(": ", to);
	}
	last = slot;
#else
	say_speaker(to, image, project, slot);
	fputs(": ", to);
#endif
#ifdef SMLM_TEXT_SEED_RAW_TEXT_SAID
	/* Seeded fault: the text is printed as it came. */
	(void)fwrite(text.bytes, 1, text.count, to);
#else
	put_untrusted(to, text);
#endif
	fputs(cut ? " [cut]\n" : "\n", to);
}
