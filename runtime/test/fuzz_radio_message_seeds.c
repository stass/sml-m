/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the fuzz target of what a board hears (fuzz_radio_message.h)
 * into the directory its argument names: each of the data of spec/bluetooth twice and
 * taken, and all of them one behind the other.
 */

#include <stdio.h>
#include <string.h>

#include "smlm_radio_message_vectors.h"

#define	VECTORS	(sizeof(smlm_radio_message_vectors) / sizeof(smlm_radio_message_vectors[0]))

static uint8_t all[VECTORS * sizeof(smlm_radio_message_vector_t)];

/* Writes bytes to dir/name; gives 0, or 1 when it cannot. */
static int
write_seed(const char *dir, const char *name, const uint8_t *bytes, size_t size)
{
	char path[1024];
	FILE *file;
	size_t written;
	int n = snprintf(path, sizeof(path), "%s/%s", dir, name);

	if (n < 0 || (size_t)n >= sizeof(path) || (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_radio_message_seeds: cannot write %s\n", name);
		return (1);
	}
	written = fwrite(bytes, 1, size, file);
	return (fclose(file) != 0 || written != size);
}

static size_t
put_packet(uint8_t *to, const smlm_radio_message_vector_t *v)
{
	to[0] = (uint8_t)v->bytes;
	memcpy(&to[1], v->data, v->bytes);
	return (1 + v->bytes);
}

int
main(int argc, char **argv)
{
	size_t size = 0;
	int failed = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_radio_message_seeds DIR\n");
		return (2);
	}
	for (size_t i = 0; i < VECTORS; i++) {
		const smlm_radio_message_vector_t *v = &smlm_radio_message_vectors[i];
		uint8_t twice[2 * sizeof(v->data) + 3];
		size_t bytes = put_packet(twice, v);

		bytes += put_packet(&twice[bytes], v);
		twice[bytes++] = 0;
		failed |= write_seed(argv[1], v->name, twice, bytes);
		size += put_packet(&all[size], v);
	}
	return (failed | write_seed(argv[1], "all", all, size));
}
