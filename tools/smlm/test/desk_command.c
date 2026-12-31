/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm run and smlm stop on a computer whose one board is that of the desk
 * (serial_desk.h), for the tests of what a person sees: smlm linked with this in the
 * place of board_command.c is smlm but for the board.
 *
 * The environment's SMLM_DESK names a directory.  Between two commands its file
 * board.img is what the board holds, if anything.  Its file said is what a program does
 * that is started: the word running, or returned where it comes to its end, and a line
 * for each text that it says, the number of its process, a blank, and the text as the
 * firmware spells it.  A program that runs on is left with Ctrl-C once all is said.
 */

#define	_XOPEN_SOURCE	700

#include <inttypes.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "board.h"
#include "host_loop.h"
#include "serial_desk.h"

enum {
	TEXTS = 40,
	/* All is said before the desk's app_later is due. */
	EVERY_US = 10000,
	/* The load over the desk's wires and all that is said are over by then. */
	LEFT_AFTER_US = 60000000,
};

#define	PATH_BYTES	1024

typedef struct doings {
	bool		returns;
	desk_text_t	texts[TEXTS];
	char		room[TEXTS][SMLM_SLOT_ANSWER_LINE_BYTES];
	size_t		count;
} doings_t;

static _Noreturn void
give_up(const char *what)
{
	fprintf(stderr, "the desk of SMLM_DESK: %s\n", what);
	exit(HOST_EXIT_REFUSED);
}

static void
path_of(char path[static PATH_BYTES], const char *name)
{
	const char *const directory = getenv("SMLM_DESK");

	if (directory == NULL || snprintf(path, PATH_BYTES, "%s/%s", directory,
	    name) >= PATH_BYTES)
		give_up("no directory, or a long name");
}

static void
read_doings(doings_t *out)
{
	char path[PATH_BYTES], line[SMLM_SLOT_ANSWER_LINE_BYTES];
	FILE *f;

	path_of(path, "said");
	f = fopen(path, "r");
	if (f == NULL || fgets(line, sizeof(line), f) == NULL)
		give_up("no file said");
	out->returns = strcmp(line, "returned\n") == 0;
	while (fgets(line, sizeof(line), f) != NULL) {
		char *const end = strchr(line, '\n');
		char *text;

		if (out->count == TEXTS || end == NULL)
			give_up("too many texts, or a long one");
		*end = '\0';
		out->texts[out->count].process =
		    (uint32_t)strtoul(line, &text, 10);
		if (*text != ' ')
			give_up("a text without a process");
		snprintf(out->room[out->count], sizeof(line), "%s", text + 1);
		out->texts[out->count].spelled = out->room[out->count];
		out->count++;
	}
	fclose(f);
}

/* Lays the desk, whose board holds what board.img is, if it is there. */
static void
lay(void)
{
	static uint8_t bytes[BOARD_CAPACITY];
	char path[PATH_BYTES];
	size_t size = 0;
	FILE *f;

	path_of(path, "board.img");
	f = fopen(path, "rb");
	if (f != NULL) {
		size = fread(bytes, 1, sizeof(bytes), f);
		fclose(f);
	}
	desk_lay(bytes, size);
	desk.identity = "smlmicro 00000002 " SMLM_RELEASE " Raspberry Pi Pico\n";
	desk.board.port.identity = desk.identity;
}

/* What the board holds from now on: that program, or none with NULL. */
static void
keep(const board_program_t *program)
{
	char path[PATH_BYTES];
	FILE *f;

	path_of(path, "board.img");
	if (program == NULL) {
		(void)unlink(path);
		return;
	}
	f = fopen(path, "wb");
	if (f == NULL || fwrite(program->image, 1, program->size, f) !=
	    program->size || fclose(f) != 0)
		give_up("board.img is not written");
}

static int
never_interrupted(void)
{
	return (0);
}

/*
 * The command's words to the person, and smlm's exit status; *signo is the signal of
 * the Ctrl-C that ended it, or 0.
 */
static int
work(const board_program_t *program, const char *which, int *signo)
{
	static doings_t doings;
	static char words[8192], running[32], returned[128];
	board_end_t end;
	int status;

	desk.which = which;
	if (program != NULL) {
		read_doings(&doings);
		desk.classes = &program->faults;
		desk.speech.texts = doings.texts;
		desk.speech.count = doings.count;
		desk.speech.every_us = EVERY_US;
		/* The board gives the program's processes the usual heap. */
		snprintf(running, sizeof(running), "app running %08" PRIx32
		    "\n", program->faults.heap.usual_bytes);
		snprintf(returned, sizeof(returned), "app stopped %08" PRIx32
		    "\nprocess 00000000 00000000 stopped 00000000 00000000\n"
		    "returned\n", program->faults.heap.usual_bytes);
		desk.app = running;
		if (doings.returns)
			desk.app_later = returned;
		else
			desk.interrupt_at = desk.now + LEFT_AFTER_US;
	}
	end = desk_command(program != NULL ? program->image : NULL,
	    program != NULL ? program->size : 0,
	    program != NULL ? program->project : NULL, words, sizeof(words));
	status = board_exit_status(&desk.outcome);
	*signo = end == BOARD_LEFT ? SIGINT : 0;
	fputs(desk.said, stdout);
	fputs(words, status == HOST_EXIT_SUCCESS ? stdout : stderr);
	/* The signal that ends smlm then writes out nothing. */
	fflush(stdout);
	return (status);
}

int
board_command(board_maker_t *make, void *context, const char *which, int *signo)
{
	const char *const directory = getenv("SMLM_DESK");
	board_program_t program = { .image = NULL };
	int status = HOST_EXIT_REFUSED;

	*signo = 0;
	lay();
	if (make == NULL) {
		status = work(NULL, which, signo);
		if (status == HOST_EXIT_SUCCESS)
			keep(NULL);
	} else if (make(context, directory, never_interrupted, &program,
	    &status)) {
		status = work(&program, which, signo);
		/* A program that a fault stopped is on the board too. */
		if (status == HOST_EXIT_SUCCESS || desk.outcome.changed)
			keep(&program);
	}
	desk_clear();
	return (status);
}

/* The desk's board has a load mode of its firmware's, and no loader in its chip. */
int
board_install_command(const firmware_t *firmware, const char *which, int *signo)
{
	(void)firmware;
	(void)which;
	(void)signo;
	give_up("no board on it takes smlm install");
}
