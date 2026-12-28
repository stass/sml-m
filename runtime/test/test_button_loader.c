/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The loader of the board that a button opens and whose console is Bluetooth's: what it
 * says of itself, that nothing which arrives opens or prolongs a load mode, and links
 * that end behind every byte of a load.
 */

#include <dirent.h>
#include <stdio.h>
#include <string.h>

#include "fuzz_loader.h"
#include "loader_board.h"
#include "loader_line.h"
#include "sha256.h"
#include "unit.h"

enum {
	OWN = SMLM_FUZZ_LOADER_NUMBER,
	OTHER = 9,
	IMAGE_BYTES = 400,
};

static uint8_t image[IMAGE_BYTES];

/* The lines of a whole load, and where each ends. */
static struct {
	uint8_t	bytes[2048];
	size_t	count;
} lines;

static void
add(smlm_loader_line_t line)
{
	line.number = OWN;
	lines.count += smlm_loader_line_write(&line, lines.bytes + lines.count,
	    sizeof(lines.bytes) - lines.count);
}

static void
make_load(void)
{
	smlm_loader_line_t begin = { .kind = SMLM_SLOT_LOADER_LINE_BEGIN,
	    .length = sizeof(image) };

	for (uint32_t i = 0; i < sizeof(image); i++)
		image[i] = (uint8_t)(i * 7);
	smlm_sha256(image, sizeof(image), begin.digest);
	lines.count = 0;
	add(begin);
	add((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_DATA,
	    .bytes = { image, SMLM_SLOT_DATA_BYTES } });
	add((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_DATA,
	    .offset = SMLM_SLOT_DATA_BYTES,
	    .bytes = { image + SMLM_SLOT_DATA_BYTES,
	    sizeof(image) - SMLM_SLOT_DATA_BYTES } });
	add((smlm_loader_line_t){ .kind = SMLM_SLOT_LOADER_LINE_END });
}

static void
start(smlm_unit_t *unit, loader_board_t *board, smlm_loader_t *loader)
{
	board_begin(board, false);
	SMLM_CHECK(unit, smlm_loader_begin(loader, &board->port,
	    (smlm_start_choice_t){ .mode = SMLM_SLOT_START_MODE_LOAD,
	    .number = OWN }));
}

/* The last line that the loader has said, read; false for none. */
static bool
last_line(const loader_board_t *board, uint8_t *room, smlm_loader_line_t *line)
{
	size_t end = board->out_count, from;

	if (end == 0 || board->out[end - 1] != '\n')
		return (false);
	from = --end;
	while (from > 0 && board->out[from - 1] != '\n')
		from--;
	memcpy(room, board->out + from, end - from);
	return (smlm_loader_line_read(room, end - from, SMLM_SLOT_SIDE_TO_HOST,
	    line));
}

/* The button brought this load mode, and a request is nothing to it. */
static void
test_request(smlm_unit_t *unit)
{
	smlm_loader_line_t request = { .kind = SMLM_SLOT_LOADER_LINE_REQUEST };
	uint8_t text[SMLM_SLOT_REQUEST_LINE_BYTES], room[SMLM_SLOT_ANSWER_LINE_BYTES];
	const uint32_t numbers[] = { OWN, OTHER };
	smlm_loader_line_t said = { 0 };
	loader_board_t board;
	smlm_loader_t loader;

	start(unit, &board, &loader);
	board_give(&board, &loader, NULL, 0);
	SMLM_CHECK(unit, last_line(&board, room, &said));
	SMLM_CHECK_EQ(unit, said.kind, SMLM_SLOT_LOADER_LINE_OPENING);
	SMLM_CHECK_EQ(unit, said.brought_by, SMLM_SLOT_BROUGHT_BY_BUTTON);
	SMLM_CHECK_EQ(unit, said.number, OWN);
	for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++) {
		size_t length;

		request.number = numbers[i];
		length = smlm_loader_line_write(&request, text, sizeof(text));
		board.out_count = 0;
		board_give(&board, &loader, text, length);
		SMLM_CHECK_EQ(unit, board.resets, 0);
		SMLM_CHECK(unit, board.out_count == 0);
		SMLM_CHECK_EQ(unit, board.operations, 0);
	}
	board_end(&board);
}

/* A link that ends behind any byte: the next one has a whole load to make. */
static void
test_link_ends(smlm_unit_t *unit)
{
	loader_board_t board;
	smlm_loader_t loader;

	make_load();
	for (size_t cut = 0; cut < lines.count; cut++) {
		/* What goes on from there makes no program of it. */
		if (cut > 0) {
			start(unit, &board, &loader);
			board_give(&board, &loader, lines.bytes, cut);
			SMLM_CHECK_EQ(unit, board.resets, 0);
			smlm_loader_link_ended(&loader);
			board_give(&board, &loader, lines.bytes + cut,
			    lines.count - cut);
			SMLM_CHECK_EQ(unit, board.headers, 0);
			SMLM_CHECK_EQ(unit, board.resets, 0);
			board_end(&board);
		}
		start(unit, &board, &loader);
		board_give(&board, &loader, lines.bytes, cut);
		smlm_loader_link_ended(&loader);
		board_give(&board, &loader, lines.bytes, lines.count);
		SMLM_CHECK(unit, board.broken == NULL);
		SMLM_CHECK_EQ(unit, board.headers, 1);
		SMLM_CHECK_EQ(unit, board.resets, 1);
		SMLM_CHECK(unit, memcmp(board.slot + BOARD_UNIT, image,
		    sizeof(image)) == 0);
		board_end(&board);
	}
}

/* Neither links nor lines move the deadline. */
static void
test_deadline(smlm_unit_t *unit)
{
	loader_board_t board;
	smlm_loader_t loader;

	make_load();
	start(unit, &board, &loader);
	while (board.now < SMLM_SLOT_LOAD_DEADLINE_MS) {
		SMLM_CHECK_EQ(unit, board.resets, 0);
		board_give(&board, &loader, lines.bytes, lines.count / 2);
		smlm_loader_link_ended(&loader);
		board.now += 500;
	}
	board_give(&board, &loader, NULL, 0);
	(void)smlm_loader_pass(&loader);
	SMLM_CHECK_EQ(unit, board.resets, 1);
	SMLM_CHECK_EQ(unit, board.headers, 0);
	board_end(&board);
}

/* What once broke a promise, and a load whose links end. */
static void
test_fuzz_target(smlm_unit_t *unit)
{
	static uint8_t input[1u << 14];
	char path[1024];
	struct dirent *entry;
	DIR *dir = opendir(SMLM_FUZZ_LOADER_FINDINGS);

	make_load();
	for (size_t cut = 0; cut <= lines.count; cut++) {
		input[0] = SMLM_FUZZ_LOADER_LOADER;
		memcpy(input + 1, lines.bytes, cut);
		input[1 + cut] = 0;
		memcpy(input + 2 + cut, lines.bytes, lines.count);
		smlm_fuzz_loader(input, 2 + cut + lines.count);
	}
	SMLM_CHECK(unit, dir != NULL);
	while (dir != NULL && (entry = readdir(dir)) != NULL) {
		const int n = snprintf(path, sizeof(path), "%s/%s",
		    SMLM_FUZZ_LOADER_FINDINGS, entry->d_name);
		FILE *file;

		if (entry->d_name[0] == '.' ||
		    strcmp(entry->d_name, "README.md") == 0)
			continue;
		file = n < 0 || (size_t)n >= sizeof(path) ? NULL :
		    fopen(path, "rb");
		SMLM_CHECK(unit, file != NULL);
		if (file == NULL)
			continue;
		smlm_fuzz_loader(input, fread(input, 1, sizeof(input), file));
		(void)fclose(file);
	}
	if (dir != NULL)
		(void)closedir(dir);
}

static const smlm_unit_case_t cases[] = {
	SMLM_UNIT_CASE(test_request),
	SMLM_UNIT_CASE(test_link_ends),
	SMLM_UNIT_CASE(test_deadline),
	SMLM_UNIT_CASE(test_fuzz_target),
};

int
main(int argc, char *argv[])
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
