/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* smlm install (install_command.h). */

#define	_XOPEN_SOURCE	700

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "board.h"
#include "firmware_file.h"
#include "host_loop.h"
#include "install_command.h"
#include "own_path.h"
#include "section_file.h"

#define	TOOL		"smlm"
#define	PATH_BYTES	2048
#define	LIST_BYTES	65536

typedef struct order {
	const char			*which;
	const char			*word;
	const char			*path;
	smlm_slot_esp32s3_board_t	 board;
} order_t;

static bool
read_arguments(int argc, char *argv[], order_t *out)
{
	*out = (order_t){ .which = NULL };
	for (int i = 2; i < argc; i++) {
		if (strcmp(argv[i], "--board") == 0) {
			if (out->which != NULL || i + 1 == argc ||
			    argv[i + 1][0] == '\0')
				return (false);
			out->which = argv[++i];
		} else if (out->path != NULL || argv[i][0] == '-' ||
		    argv[i][0] == '\0') {
			return (false);
		} else if (out->word == NULL) {
			out->word = argv[i];
		} else {
			out->path = argv[i];
		}
	}
	return (out->word != NULL);
}

/* ---- the paths ---------------------------------------------------------------------- */

/*
 * The file of this release for the board: an installation has its programs in one
 * directory and the firmware in another beside that.
 */
static bool
own_file(char path[static PATH_BYTES], const char *word)
{
	char root[PATH_BYTES];
	char *end;
	int length;

	if (!own_path(root, sizeof(root)))
		return (false);
	for (int up = 0; up < 2; up++) {
		end = strrchr(root, '/');
		if (end == NULL)
			return (false);
		*end = '\0';
	}
	length = snprintf(path, PATH_BYTES, "%s/firmware/smlmicro-%s-%s.bin", root,
	    SMLM_RELEASE, word);
	return (length > 0 && length < PATH_BYTES);
}

/* Where the path's last name begins. */
static const char *
name_of(const char *path)
{
	const char *const slash = strrchr(path, '/');

	return (slash == NULL ? path : slash + 1);
}

/* The list's path, in the directory of the file. */
static bool
list_beside(char path[static PATH_BYTES], const char *file)
{
	const int directory = (int)(name_of(file) - file);
	const int length = snprintf(path, PATH_BYTES, "%.*s%s", directory, file,
	    FIRMWARE_LIST);

	return (length > 0 && length < PATH_BYTES);
}

/* ---- the words ---------------------------------------------------------------------- */

static void
put(FILE *to, const char *text)
{
	put_untrusted(to, untrusted_string(text));
}

static void
say_unknown_board(const char *word)
{
	smlm_slot_esp32s3_board_t board;
	char known[FIRMWARE_WORD];

	fputs("smlm install has no board \"", stderr);
	put(stderr, word);
	fputs("\". It has:", stderr);
	for (unsigned row = 0; firmware_board(row, &board); row++) {
		firmware_word(board, known);
		fprintf(stderr, "%s %s", row == 0 ? "" : ",", known);
	}
	fputs(". Another board's page says how SML/M gets on it.\n", stderr);
}

static void
say_refusal(const order_t *o, const char *path, firmware_verdict_t verdict,
    const firmware_t *firmware)
{
	put(stderr, path);
	switch (verdict) {
	case FIRMWARE_GOOD:
		break;
	case FIRMWARE_UNLISTED:
		fputs(" is not in the list " FIRMWARE_LIST " beside it, so nothing says "
		    "whether it is whole.", stderr);
		break;
	case FIRMWARE_DAMAGED:
		fputs(" is damaged: its digest is not the one in " FIRMWARE_LIST
		    ". Get it again.", stderr);
		break;
	case FIRMWARE_NONE:
		fputs(" is not a whole firmware for the board ", stderr);
		put(stderr, o->word);
		fputs(".", stderr);
		break;
	case FIRMWARE_OTHER_BOARD:
		fputs(" is the firmware of another board: ", stderr);
		put(stderr, firmware->identity.board.untrusted);
		fputs(".", stderr);
		break;
	case FIRMWARE_OTHER_FORMAT:
		fputs(" is SML/M ", stderr);
		put(stderr, firmware->identity.version.untrusted);
		fputs(", whose programs this smlm cannot load. Use the smlm of that "
		    "release.", stderr);
		break;
	}
	fputs(" Nothing was erased.\n", stderr);
}

/* What is about to be erased, for whoever then chooses the board. */
static void
say_plan(const char *path, const firmware_t *firmware)
{
	static_assert(FIRMWARE_FILE_BYTES >= 1000000,
	    "the count of bytes has three groups of digits");
	const unsigned bytes = FIRMWARE_FILE_BYTES;

	fputs("SML/M ", stdout);
	put(stdout, firmware->identity.version.untrusted);
	fputs(" for the ", stdout);
	put(stdout, firmware->identity.board.untrusted);
	fputs(", from ", stdout);
	put(stdout, path);
	printf(".\nInstalling it erases the first %u,%03u,%03u bytes of the board's "
	    "flash. The software and the program that are on it now start no more, and "
	    "smlm keeps no copy of them. The rest of the flash stays as it is.\n"
	    "Nothing tells smlm that the board is a ",
	    bytes / 1000000, bytes / 1000 % 1000, bytes % 1000);
	put(stdout, firmware->identity.board.untrusted);
	fputs(". On another one this firmware drives the wrong pins.\n"
	    "It takes some ten seconds, and a slow board minutes. Leave the cable in "
	    "until smlm says that SML/M is installed.\n", stdout);
	(void)fflush(stdout);
}

/* ---- the command -------------------------------------------------------------------- */

/* The file and its list, read and judged; its bytes are the caller's to free. */
static bool
read_firmware(const order_t *o, const char *path, section_file_t *file,
    firmware_t *out)
{
	char list_path[PATH_BYTES];
	section_file_t list;
	firmware_verdict_t verdict;

	if (!list_beside(list_path, path)) {
		fputs(TOOL ": the path of the firmware's file is too long\n", stderr);
		return (false);
	}
	/* A longer file is read as one byte too long, and refused for that. */
	if (!section_read(TOOL, untrusted_string(path), FIRMWARE_FILE_BYTES + 1,
	    file))
		return (false);
	if (!section_read(TOOL, untrusted_string(list_path), LIST_BYTES, &list)) {
		fputs("The list of digests belongs beside the firmware's file, and "
		    "without it nothing says whether the file is whole. Nothing was "
		    "erased.\n", stderr);
		return (false);
	}
	verdict = firmware_judge(file->bytes, file->size, name_of(path), list.bytes,
	    list.size, o->board, out);
	free(list.bytes);
	if (verdict != FIRMWARE_GOOD)
		say_refusal(o, path, verdict, out);
	return (verdict == FIRMWARE_GOOD);
}

static int
install(const order_t *o, int *signo)
{
	section_file_t file = { .bytes = NULL };
	char own[PATH_BYTES], word[FIRMWARE_WORD];
	const char *path = o->path;
	firmware_t firmware;
	int status = HOST_EXIT_REFUSED;

	if (path == NULL) {
		firmware_word(o->board, word);
		if (!own_file(own, word)) {
			fputs(TOOL ": the directory of this smlm could not be found\n",
			    stderr);
			return (status);
		}
		path = own;
	}
	if (read_firmware(o, path, &file, &firmware)) {
		say_plan(path, &firmware);
		status = board_install_command(&firmware, o->which, signo);
	} else if (o->path == NULL && access(path, F_OK) != 0) {
		fputs("This installation of SML/M has no firmware for that board. If you "
		    "have the file, name it behind the board. Nothing was erased.\n",
		    stderr);
	}
	free(file.bytes);
	return (status);
}

bool
install_command(int argc, char *argv[], int *status, int *signo)
{
	order_t o;

	if (!read_arguments(argc, argv, &o))
		return (false);
	*signo = 0;
	*status = HOST_EXIT_REFUSED;
	if (firmware_board_of(o.word, &o.board))
		*status = install(&o, signo);
	else
		say_unknown_board(o.word);
	return (true);
}
