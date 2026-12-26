/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of a characteristic's fuzz target (fuzz_characteristic.h)
 * into the directory its argument names.
 */

#include <stdio.h>

#include "fuzz_characteristic.h"

/* Writes the seed to dir under its name; gives 0, or 1 when it cannot. */
static int
write_seed(const char *dir, const smlm_fuzz_characteristic_seed_t *seed)
{
	char path[1024];
	FILE *file;
	const int n = snprintf(path, sizeof(path), "%s/%s", dir, seed->name);

	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_characteristic_seeds: cannot write %s\n",
		    seed->name);
		return (1);
	}
	if (fwrite(seed->bytes, 1, seed->size, file) != seed->size) {
		fclose(file);
		return (1);
	}
	return (fclose(file) != 0);
}

int
main(int argc, char **argv)
{
	int failed = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_characteristic_seeds DIR\n");
		return (2);
	}
	for (size_t i = 0; i < SMLM_FUZZ_CHARACTERISTIC_SEEDS; i++)
		failed |= write_seed(argv[1], &smlm_fuzz_characteristic_seeds[i]);
	return (failed);
}
