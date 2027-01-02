/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a person is told of a program that keeps a value, from the store to the words: the
 * store of a board in logical time (store_board.h), the firmware's report of it
 * (report.h), its reader and smlm's sentences (program_words.h).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file_sink.h"
#include "program_words.h"
#include "report.h"
#include "slot_report.h"
#include "store_board.h"
#include "unit.h"

#define	WAITED	"The program changes what it keeps faster than the board's memory "	\
	"should be written, so the board now saves the newest values once in 13 "	\
	"seconds.\n"
#define	FAILED	"The board could not confirm that it saved what the program keeps. "	\
	"The latest values may be lost when its power is removed, and it saves no "	\
	"more until it starts again.\n"
#define	UNREAD	"The board could not read what it keeps, so this run starts from the "	\
	"first values and saves nothing.\n"

enum {
	FRAME = 16,
	MINUTE = 60 * 1000,
	HOUR = 60 * MINUTE,
	/* Between two reports of a change. */
	PAUSE = 500,
};

/* ---- the engine of this test: one app, whose process runs on --------------------- */

struct smlm_engine {
	smlm_app_health_t	app;
};

void
smlm_health(const smlm_engine_t *, smlm_health_report_t *)
{
	abort();
}

bool
smlm_health_app(const smlm_engine_t *e, smlm_app_id_t, smlm_app_health_t *out)
{
	*out = e->app;
	return (true);
}

bool
smlm_health_process(const smlm_engine_t *, smlm_app_id_t, uint32_t,
    smlm_process_health_t *out)
{
	*out = (smlm_process_health_t){ .state = SMLM_PROCESS_LIVE };
	return (true);
}

uint32_t
smlm_health_callers(const smlm_engine_t *, smlm_app_id_t, uint32_t,
    uint32_t[static SMLM_HEALTH_CALLERS])
{
	return (0);
}

bool
smlm_text_next(const smlm_engine_t *, smlm_app_id_t, smlm_text_item_t *)
{
	return (false);
}

bool
smlm_text_release(smlm_engine_t *, smlm_app_id_t, uint64_t)
{
	return (false);
}

void
smlm_text_mark(smlm_engine_t *, smlm_app_id_t)
{
}

/* ---- a board and the person who watches it ---------------------------------------- */

typedef struct watched {
	store_board_t		*board;
	smlm_engine_t		 engine;
	smlm_ready_report_t	 writer;
	smlm_slot_reader_t	 reader;
	smlm_slot_report_t	 was;
	uint32_t		 reports;
	uint32_t		 number;	/* that the program set last */
	FILE			*words;
} watched_t;

/* A start of the board, whose program keeps values values, 0 or 1. */
static void
start(watched_t *w, uint32_t values)
{
	static const smlm_ready_start_t found = {
		.slot = SMLM_SLOT_SLOT_STATE_PRESENT,
		.image = { .bytes = (const uint8_t *)"an image", .size = 8 } };
	static const smlm_config_t config;

	store_board_start(w->board, values);
	while (w->board->store.state == SMLM_STORE_READING)
		store_board_step(w->board);
	smlm_ready_report_begin(&w->writer, SMLM_SLOT_IDENTITY_START
	    " 0.1 A Board\n", &config, PAUSE, &found, &w->engine, SMLM_OK);
	smlm_ready_report_store(&w->writer, &w->board->store, STORE_BOARD_PACE);
	smlm_slot_reader_begin(&w->reader);
	w->was = (smlm_slot_report_t){ 0 };
	w->reports = 0;
}

static watched_t *
watched_new(void)
{
	watched_t *const w = calloc(1, sizeof(*w));

	if (w == NULL || (w->words = tmpfile()) == NULL)
		abort();
	w->board = store_board_new();
	w->engine.app = (smlm_app_health_t){ .state = SMLM_APP_RUNNING,
	    .processes = 1 };
	return (w);
}

static void
watched_end(watched_t *w)
{
	fclose(w->words);
	free(w->board);
	free(w);
}

/* Hands the person what the board has to say. */
static void
listen(watched_t *w)
{
	static const fault_image_t image;
	const char *bytes;
	size_t count;

	while ((bytes = smlm_ready_report_next(&w->writer, w->board->now, 1,
	    &count)) != NULL) {
		for (size_t i = 0; i < count; i++) {
			if (smlm_slot_reader_take(&w->reader, (uint8_t)bytes[i]) !=
			    SMLM_SLOT_READING_WHOLE)
				continue;
			board_say_changes(file_sink(w->words), &image, NULL, &w->was,
			    &w->reader.report);
			w->was = w->reader.report;
			w->reports++;
		}
		smlm_ready_report_took(&w->writer, count);
	}
}

/* For so long the program sets another number in each step. */
static void
play(watched_t *w, uint64_t span, uint32_t step)
{
	const uint64_t end = w->board->now + span;

	while (w->board->now + step <= end) {
		store_board_run(w->board, w->board->now + step);
		store_board_set(w->board, ++w->number);
		listen(w);
	}
}

/* Whether that is all that was said since the last time. */
static bool
told(watched_t *w, const char *words)
{
	char text[1024] = "";
	size_t count;

	rewind(w->words);
	count = fread(text, 1, sizeof(text) - 1, w->words);
	text[count] = '\0';
	fclose(w->words);
	w->words = tmpfile();
	if (w->words == NULL)
		abort();
	if (strcmp(text, words) != 0)
		printf("said:\n%s\nnot:\n%s\n", text, words);
	return (strcmp(text, words) == 0);
}

/* A program that changes its value now and then is told nothing, and so is one that keeps no value. */
static void
test_saves(smlm_unit_t *unit)
{
	watched_t *const w = watched_new();

	start(w, 1);
	play(w, 2 * HOUR, MINUTE);
	SMLM_CHECK(unit, told(w, ""));
	SMLM_CHECK_EQ(unit, w->reports, 1);
	SMLM_CHECK_EQ(unit, w->was.store.state, SMLM_SLOT_STORE_STATE_SAVES);
	start(w, 0);
	listen(w);
	SMLM_CHECK(unit, told(w, ""));
	SMLM_CHECK_EQ(unit, w->was.store.state, 0);
	watched_end(w);
}

/*
 * A value set in every frame: one sentence, with the pace, though the program then rests
 * until its saves wait no more and begins again; and one more in the next start.
 */
static void
test_every_frame(smlm_unit_t *unit)
{
	watched_t *const w = watched_new();

	start(w, 1);
	play(w, MINUTE, FRAME);
	SMLM_CHECK(unit, told(w, ""));
	for (uint32_t i = 0; i < 3; i++) {
		play(w, HOUR / 4, FRAME);
		play(w, HOUR, MINUTE);
	}
	SMLM_CHECK(unit, told(w, WAITED));
	SMLM_CHECK_EQ(unit, w->reports, 2);
	start(w, 1);
	play(w, HOUR / 4, FRAME);
	SMLM_CHECK(unit, told(w, WAITED));
	watched_end(w);
}

/* A memory that refuses each write, or each erase, or the start's read. */
static void
test_refuses(smlm_unit_t *unit)
{
	static const struct {
		smlm_range_work_t	refuses;
		const char		*words;
	} kinds[] = {
		{ SMLM_RANGE_WRITE, FAILED },
		{ SMLM_RANGE_ERASE, FAILED },
		{ SMLM_RANGE_READ, UNREAD },
	};
	watched_t *const w = watched_new();

	for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
		w->board->refuses = kinds[i].refuses;
		start(w, 1);
		play(w, HOUR / 4, FRAME);
		SMLM_CHECK(unit, told(w, kinds[i].words));
	}
	/* One that fails once it has been slow is told of both, in that order. */
	w->board->refuses = SMLM_RANGE_NOTHING;
	start(w, 1);
	play(w, HOUR / 4, FRAME);
	w->board->refuses = SMLM_RANGE_WRITE;
	play(w, HOUR / 4, FRAME);
	SMLM_CHECK(unit, told(w, WAITED FAILED));
	SMLM_CHECK_EQ(unit, w->reports, 3);
	watched_end(w);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_saves),
	SMLM_UNIT_CASE(test_every_frame),
	SMLM_UNIT_CASE(test_refuses),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
