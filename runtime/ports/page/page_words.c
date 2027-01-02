/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* smlm's words on the board that a page draws (page_words.h). */

#include "page.h"
#include "page_words.h"
#include "places.h"
#include "program_words.h"
#include "report.h"
#include "sink.h"
#include "slot_report.h"
#include "source_map.h"
#include "verdict_words.h"

enum {
	/* The most needs and the most classes of a project file, and its text. */
	PLACES = 128,
	PROJECT_BYTES = 8192,
	WORDS_BYTES = 8192,
	/* The lines of words that say which line of the author's they name. */
	ABOUTS = 64,
	/* The report's reader is there for the whole of the program. */
	OPENING = 1,
};

static const char identity[] = SMLM_SLOT_IDENTITY_START " " SMLM_READY_RELEASE
    " Pico\n";
static const char cut_mark[] = "...\n";

static struct {
	bool		begun;
	bool		refused;	/* by the verdict, not said yet */
	smlm_verdict_t	verdict;
	smlm_ready_report_t	writer;
	smlm_slot_reader_t	reader;
	smlm_slot_report_t	was;	/* the report said last */
	fault_image_t	image;

	uint32_t	project_bytes;	/* of the text, until it is read */
	char		project_text[PROJECT_BYTES];
	project_t	project;
	project_need_t	needs[PLACES];
	project_class_t	classes[PLACES];
	bool		has_project;

	uint32_t	about_count;
	struct {
		uint32_t	offset;	/* of the words' line */
		int32_t		line;	/* as smlm_page_words_about() gives it */
	} abouts[ABOUTS];

	uint32_t	count;
	bool		cut;
	char		words[WORDS_BYTES + sizeof(cut_mark) - 1];
} said;

/* ---- the project file ------------------------------------------------------ */

static void
forget_project(void)
{
	said.project = (project_t){ .needs = said.needs, .classes = said.classes };
	said.has_project = false;
	said.project_bytes = 0;
}

uint8_t *
smlm_page_project_room_for(uint32_t bytes)
{
	forget_project();
	if (bytes == 0 || bytes > PROJECT_BYTES)
		return (NULL);
	said.project_bytes = bytes;
	return ((uint8_t *)said.project_text);
}

/* Reads the file's name and the places behind it; false where they are not those. */
static bool
read_project(void)
{
	const uint32_t bytes = said.project_bytes;
	uint32_t name = 0;

	while (name < bytes && said.project_text[name] != '\n')
		name++;
	if (name == 0 || name == bytes || name >= PROJECT_NAME_BYTES)
		return (false);
	__builtin_memcpy(said.project.file_untrusted, said.project_text, name);
	return (places_read(&said.project, &said.project_text[name + 1],
	    bytes - name - 1, PLACES));
}

/* ---- the words ------------------------------------------------------------- */

/* The sink: once a piece finds no room, the words end there. */
static void
take([[maybe_unused]] void *context, const char *bytes, size_t count)
{
	said.cut = said.cut || count > WORDS_BYTES - said.count;
	if (said.cut)
		return;
	__builtin_memcpy(&said.words[said.count], bytes, count);
	said.count += (uint32_t)count;
}

/* A line past the room goes without: it says its place in words. */
static void
note_about([[maybe_unused]] void *context, sink_source_t source, uint32_t line)
{
	if (said.about_count == ABOUTS || line > INT32_MAX)
		return;
	said.abouts[said.about_count].offset = said.count;
	said.abouts[said.about_count].line = source == SINK_PROGRAM ?
	    (int32_t)line : -(int32_t)line;
	said.about_count++;
}

/* Says of the report that has come what the one before it did not. */
static void
say_report(void)
{
	const sink_t to = { .take = take, .about = note_about };
	const smlm_slot_report_t *const report = &said.reader.report;
	const project_t *const project = said.has_project ? &said.project : NULL;

	if (report->load == SMLM_SLOT_LINE_KIND_REFUSED)
		board_say_refusal(to, &said.image, project, report);
	else
		board_say_changes(to, &said.image, project, &said.was, report);
	said.was = *report;
}

void
smlm_page_words_clear(void)
{
	said.begun = false;
	said.refused = false;
	forget_project();
}

void
smlm_page_words_refused(const smlm_verdict_t *verdict)
{
	smlm_page_words_clear();
	said.refused = true;
	said.verdict = *verdict;
}

void
smlm_page_words_begin(const smlm_config_t *config, smlm_engine_t *engine,
    const smlm_image_t *image, smlm_err loaded)
{
	/* Whoever loads a slot knows what it holds, so the digest is not read. */
	const smlm_ready_start_t start = { .slot = SMLM_SLOT_SLOT_STATE_PRESENT,
	    .image = *image };

	said.has_project = read_project();
	fault_image_read(&said.image, image->bytes, image->size);
	smlm_ready_report_begin(&said.writer, identity, config, 0, &start, engine,
	    loaded);
	smlm_slot_reader_begin(&said.reader);
	__builtin_memset(&said.was, 0, sizeof(said.was));
	said.begun = true;
}

uint32_t
smlm_page_words_make(uint64_t now)
{
	const sink_t to = { .take = take };
	const char *piece;
	size_t count;

	said.count = 0;
	said.about_count = 0;
	said.cut = false;
	if (said.refused) {
		said.refused = false;
		verdict_say(to, &said.verdict);
		sink_text(to, "\n");
		return (said.count);
	}
	if (!said.begun)
		return (0);
	while ((piece = smlm_ready_report_next(&said.writer, now, OPENING,
	    &count)) != NULL) {
		for (size_t i = 0; i < count; i++)
			if (smlm_slot_reader_take(&said.reader, (uint8_t)piece[i]) ==
			    SMLM_SLOT_READING_WHOLE)
				say_report();
		smlm_ready_report_took(&said.writer, count);
	}
	if (said.cut) {
		__builtin_memcpy(&said.words[said.count], cut_mark,
		    sizeof(cut_mark) - 1);
		said.count += sizeof(cut_mark) - 1;
	}
	return (said.count);
}

int32_t
smlm_page_words_about(uint32_t offset)
{
	for (uint32_t i = 0; i < said.about_count; i++)
		if (said.abouts[i].offset == offset)
			return (said.abouts[i].line);
	return (0);
}

const uint8_t *
smlm_page_words_address(void)
{
	return ((const uint8_t *)said.words);
}
