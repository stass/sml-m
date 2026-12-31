/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The project of a directory (project.h). */

#define	_XOPEN_SOURCE	700

#include <sys/types.h>
#include <sys/stat.h>

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "project.h"
#include "section_file.h"
#include "own_path.h"

#define	FILE_ENDING	".toml"
#define	PROGRAM_ENDING	".sml"
#define	COMPILER	"smlmc"

/* Longer than any build: smlmc is ended by the person, or by this at last. */
#define	BUILD_SECONDS	3600

/* ---- the files ----------------------------------------------------------- */

static bool
is_file(const char *path)
{
	struct stat found;

	return (stat(path, &found) == 0 && S_ISREG(found.st_mode));
}

/* Whether a name of the directory is a project file's. */
static int
is_project_file(const struct dirent *entry)
{
	const size_t length = strlen(entry->d_name);
	const size_t ending = strlen(FILE_ENDING);

	return (entry->d_name[0] != '.' && length > ending &&
	    strcmp(entry->d_name + length - ending, FILE_ENDING) == 0 &&
	    is_file(entry->d_name));
}

static void
say_many(FILE *to, struct dirent *const *found, int count)
{
	fprintf(to, "There are %d project files in this directory:", count);
	for (int i = 0; i < count; i++) {
		fputc(' ', to);
		put_untrusted(to, untrusted_string(found[i]->d_name));
	}
	fputs(". Keep one project in a directory.\n", to);
}

/* Takes the names from that of the project file; false when they are too long. */
static bool
take_names(project_t *project, const char *file)
{
	const int stem = (int)(strlen(file) - strlen(FILE_ENDING));
	const int length = snprintf(project->program_untrusted,
	    PROJECT_NAME_BYTES, "%.*s" PROGRAM_ENDING, stem, file);

	(void)snprintf(project->name_untrusted, PROJECT_NAME_BYTES, "%.*s",
	    stem, file);
	return (length > 0 && length < PROJECT_NAME_BYTES &&
	    snprintf(project->file_untrusted, PROJECT_NAME_BYTES, "%s",
	    file) < PROJECT_NAME_BYTES);
}

bool
project_find(project_t *project, FILE *to)
{
	struct dirent **found = NULL;
	const int count = scandir(".", &found, is_project_file, alphasort);
	bool taken = false;

	if (count < 0) {
		fputs("This directory could not be read.\n", to);
	} else if (count == 0) {
		fputs("There is no project file, a file NAME" FILE_ENDING
		    ", in this directory. Run smlm run where the project is.\n",
		    to);
	} else if (count > 1) {
		say_many(to, found, count);
	} else if (!take_names(project, found[0]->d_name)) {
		fputs("The name of the project file is too long.\n", to);
	} else if (!is_file(project->program_untrusted)) {
		put_untrusted(to, untrusted_string(project->file_untrusted));
		fputs(" needs its program, ", to);
		put_untrusted(to,
		    untrusted_string(project->program_untrusted));
		fputs(", beside it, and there is none.\n", to);
	} else {
		taken = true;
	}
	for (int i = 0; i < count; i++)
		free(found[i]);
	free(found);
	return (taken);
}

/* ---- the build ------------------------------------------------------------ */

/* The smlmc beside this program, or its bare name, for PATH to find. */
static void
compiler_path(char path[static PROJECT_PATH_BYTES])
{
	if (!program_beside(path, PROJECT_PATH_BYTES, COMPILER))
		memcpy(path, COMPILER, sizeof(COMPILER));
}

/* The name as an argument, which must not be taken for an option. */
static void
argument(char out[static PROJECT_NAME_BYTES + 2], const char *name)
{
	(void)snprintf(out, PROJECT_NAME_BYTES + 2, "%s%s",
	    name[0] == '-' ? "./" : "", name);
}

tool_end_t
project_build(const project_t *project, const char *image, const char *places,
    int (*interrupted)(void), int *status)
{
	char compiler[PROJECT_PATH_BYTES];
	char file[PROJECT_NAME_BYTES + 2], program[PROJECT_NAME_BYTES + 2];
	char build[] = "build", option[] = "--places";
	char debug[] = "--debug";
	char *const argv[] = { compiler, build, debug, option,
	    (char *)(uintptr_t)places, file, program, (char *)(uintptr_t)image, NULL };

	compiler_path(compiler);
	argument(file, project->file_untrusted);
	argument(program, project->program_untrusted);
	return (tool_run_openly(argv, BUILD_SECONDS, interrupted, status));
}

/* ---- the places ------------------------------------------------------------ */

bool
project_take_places(project_t *project, char *text, size_t length)
{
	size_t lines = 0;

	project->text = text;
	for (size_t i = 0; i < length; i++)
		lines += text[i] == '\n';
	project->needs = calloc(lines + 1, sizeof(project->needs[0]));
	project->classes = calloc(lines + 1, sizeof(project->classes[0]));
	return (project->needs != NULL && project->classes != NULL &&
	    places_read(project, text, length, lines));
}

void
project_release(project_t *project)
{
	free(project->text);
	free(project->needs);
	free(project->classes);
	*project = (project_t){ .text = NULL };
}
