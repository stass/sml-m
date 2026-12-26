/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the fuzz target of a board's check of its radio
 * into the directory its argument names: every board of the specification.
 */

#include <stdio.h>

#include "fuzz_bluetooth_check.h"
#include "smlm_bluetooth_check_vectors.h"

int
main(int argc, char **argv)
{
	static uint8_t bytes[SMLM_FUZZ_BLUETOOTH_BYTES];
	char path[1024];

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_bluetooth_check_seeds DIR\n");
		return (2);
	}
	for (size_t i = 0; i < sizeof(smlm_bluetooth_check_vector) /
	    sizeof(smlm_bluetooth_check_vector[0]); i++) {
		const smlm_bluetooth_board_t *board =
		    &smlm_bluetooth_check_vector[i];
		const size_t size = smlm_fuzz_bluetooth_check_encode(board,
		    bytes);
		FILE *file;
		int n = snprintf(path, sizeof(path), "%s/%s", argv[1],
		    board->name);
		bool written;

		if (n < 0 || (size_t)n >= sizeof(path) ||
		    (file = fopen(path, "wb")) == NULL) {
			fprintf(stderr,
			    "fuzz_bluetooth_check_seeds: cannot write %s\n",
			    board->name);
			return (1);
		}
		written = fwrite(bytes, 1, size, file) == size;
		if (fclose(file) != 0 || !written)
			return (1);
	}
	return (0);
}
