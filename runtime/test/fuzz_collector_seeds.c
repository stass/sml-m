/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the collector's fuzz target (collector_seeds.h)
 * into a directory, one file for each input, for make soak.
 */

#include <stdio.h>

#include "collector_seeds.h"

int
main(int argc, char *argv[])
{
	uint8_t input[SMLM_FUZZ_COLLECTOR_MAX_INPUT];
	char path[1024];
	FILE *file;
	size_t size;
	bool written;
	int n;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_collector_seeds DIRECTORY\n");
		return (2);
	}
	for (uint32_t i = 0; i < COLLECTOR_SEEDS; i++) {
		size = collector_seed(i, input);
		n = snprintf(path, sizeof(path), "%s/%03u", argv[1],
		    (unsigned)i);
		file = n < 0 || (size_t)n >= sizeof(path) ? NULL :
		    fopen(path, "wbx");
		if (file == NULL) {
			perror(argv[1]);
			return (1);
		}
		written = fwrite(input, 1, size, file) == size;
		if (fclose(file) != 0 || !written) {
			perror(path);
			return (1);
		}
	}
	return (0);
}
