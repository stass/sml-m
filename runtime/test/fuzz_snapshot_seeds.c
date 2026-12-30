/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The seed corpus of the fuzz target of the reader of a snapshot (fuzz_snapshot.h).
 *
 *	fuzz_snapshot_seeds DIR
 *
 * Writes its sample to DIR/sample, and to DIR/resealed the same, whose records are
 * given new checksums before they are read.
 */

#include <stdio.h>

#include "fuzz_snapshot.h"

static bool
put(const char *dir, const char *name, const uint8_t *input, size_t size)
{
	char path[1024];
	const int n = snprintf(path, sizeof(path), "%s/%s", dir, name);
	FILE *file;
	bool whole;

	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_snapshot_seeds: cannot write %s\n", name);
		return (false);
	}
	whole = fwrite(input, 1, size, file) == size;
	return (fclose(file) == 0 && whole);
}

int
main(int argc, char **argv)
{
	static uint8_t input[SMLM_FUZZ_SNAPSHOT_MAX_INPUT];
	const size_t size = smlm_fuzz_snapshot_sample(input);

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_snapshot_seeds DIR\n");
		return (2);
	}
	if (!put(argv[1], "sample", input, size))
		return (1);
	input[0] = 1;
	return (!put(argv[1], "resealed", input, size));
}
