/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
/*
 * fuzz_firmware_file_seeds DIR: writes the seed corpus of fuzz_firmware_file to DIR: a
 * good file under a list of three, under one that has another's digest, and one that
 * has another's name; a file that is said to be for another board; and a short one.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "fuzz_firmware_file.h"

/* The line of the file, with its own digest and with another's. */
#define	LINE		"#  " SMLM_FUZZ_FIRMWARE_FILE_NAME "\n"
#define	ZEROS		"00000000000000000000000000000000"
#define	OTHER		ZEROS ZEROS "  "

/* Writes the flags, a changed file's head and line, and the list. */
static bool
write_seed(const char *dir, const char *name, int flags, const char *line,
    const char *list)
{
	const size_t head = (flags & SMLM_FUZZ_FIRMWARE_FILE_CHANGED) != 0 ?
	    SMLM_FUZZ_FIRMWARE_FILE_HEAD : 0;
	char path[1024];
	FILE *file;
	bool written;

	if (snprintf(path, sizeof(path), "%s/%s", dir, name) >=
	    (int)sizeof(path) || (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_firmware_file_seeds: cannot write %s\n",
		    name);
		return (false);
	}
	written = fputc(flags, file) != EOF &&
	    fwrite(smlm_fuzz_firmware_file_head, 1, head, file) == head &&
	    fputs(line, file) != EOF && fputs(list, file) != EOF;
	return (fclose(file) == 0 && written);
}

int
main(int argc, char **argv)
{
	bool written = true;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_firmware_file_seeds DIR\n");
		return (2);
	}
	written &= write_seed(argv[1], "good", 0, "",
	    OTHER "smlmicro-0.1-macos.zip\n" LINE OTHER "source.tar.gz\n");
	written &= write_seed(argv[1], "damaged", 0, "",
	    OTHER SMLM_FUZZ_FIRMWARE_FILE_NAME "\n" LINE);
	written &= write_seed(argv[1], "unlisted", 0, "",
	    "#  x" SMLM_FUZZ_FIRMWARE_FILE_NAME "\n");
	written &= write_seed(argv[1], "changed", SMLM_FUZZ_FIRMWARE_FILE_CHANGED,
	    SMLM_FUZZ_FIRMWARE_FILE_IDENTITY, LINE);
	written &= write_seed(argv[1], "other_board",
	    SMLM_FUZZ_FIRMWARE_FILE_CHANGED, "smlmicro 00000002 0.1 U-Deck\n",
	    LINE);
	written &= write_seed(argv[1], "short", SMLM_FUZZ_FIRMWARE_FILE_SHORT, "",
	    LINE);
	return (written ? 0 : 1);
}
