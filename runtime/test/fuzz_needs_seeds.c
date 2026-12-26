/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The seed corpus of the fuzz target of the section on needs (fuzz_needs.h).
 *
 *	fuzz_needs_seeds DIR
 *
 * Writes its sample to DIR/sample.
 */

#include <stdio.h>

#include "fuzz_needs.h"

int
main(int argc, char **argv)
{
	static uint8_t input[SMLM_FUZZ_NEEDS_MAX_INPUT];
	const size_t size = smlm_fuzz_needs_sample(input);
	char path[1024];
	FILE *file;
	int n;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_needs_seeds DIR\n");
		return (2);
	}
	n = snprintf(path, sizeof(path), "%s/sample", argv[1]);
	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_needs_seeds: cannot write sample\n");
		return (1);
	}
	if (fwrite(input, 1, size, file) != size) {
		fclose(file);
		return (1);
	}
	return (fclose(file) != 0);
}
