/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the speech codec's fuzz target into the directory
 * its argument names: each block of the vectors, and the first one with a step
 * beyond the table, cut to a block's shortest length, and with a byte missing.
 */

#include <stdio.h>
#include <string.h>

#include "smlm_speech_vectors.h"

/* Writes bytes to dir/name; gives 0, or 1 when it cannot. */
static int
write_seed(const char *dir, const char *name, const uint8_t *bytes,
    size_t size)
{
	char path[1024];
	FILE *file;
	size_t written;
	int n = snprintf(path, sizeof(path), "%s/%s", dir, name);

	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_speech_seeds: cannot write %s\n", name);
		return (1);
	}
	written = fwrite(bytes, 1, size, file);
	return (fclose(file) != 0 || written != size);
}

int
main(int argc, char **argv)
{
	const smlm_speech_vector_t *v = smlm_speech_vectors;
	uint8_t block[SMLM_SPEECH_BLOCK_BYTES];
	int failed = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_speech_seeds DIR\n");
		return (2);
	}
	for (size_t i = 0;
	    i < sizeof(smlm_speech_vectors) / sizeof(smlm_speech_vectors[0]);
	    i++)
		failed |= write_seed(argv[1], v[i].name, v[i].block, v[i].size);
	memcpy(block, v[0].block, sizeof(block));
	failed |= write_seed(argv[1], "shortest", block,
	    SMLM_SPEECH_HEAD_BYTES);
	failed |= write_seed(argv[1], "byte_missing", block,
	    sizeof(block) - 1);
	block[SMLM_SPEECH_HEAD_STEP] = UINT8_MAX;
	failed |= write_seed(argv[1], "step_beyond", block, sizeof(block));
	return (failed);
}
