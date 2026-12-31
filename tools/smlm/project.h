/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The project of a directory: its project file NAME.toml and the program
 * NAME.sml beside it, how smlmc builds them, and where the project file states
 * what the image holds of it.
 *
 * Every text here is a person's or a file system's, untrusted, and reaches a
 * terminal only escaped.
 */

#ifndef SMLM_PROJECT_H
#define SMLM_PROJECT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "places.h"
#include "tool_run.h"

#define	PROJECT_PATH_BYTES	1024

/*
 * Finds the project of the current directory; false, with why on the stream
 * to, when it has none, more than one, or one without its program.
 */
bool	project_find(project_t *project, FILE *to);

/*
 * Builds the project with smlmc, whose words go where this program's go: the
 * image to the file at image, the places to the one at places.  *status is as
 * tool_run_openly() gives it.  smlmc is the program in the directory of this one, or
 * else the one that PATH finds.
 */
tool_end_t	project_build(const project_t *project, const char *image,
    const char *places, int (*interrupted)(void), int *status);

/*
 * Reads the places from the length bytes at text, which the project takes as
 * its own.  False when they are not places.
 */
bool	project_take_places(project_t *project, char *text, size_t length);

/* Frees what the places hold. */
void	project_release(project_t *project);

#endif /* !SMLM_PROJECT_H */
