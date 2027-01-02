/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the seed corpus of the denser speech codec's fuzz target into the directory its
 * argument names: the blocks of a voice in a row, each other block, a block with a byte
 * missing, its first frame alone, and the sounds of each kind as samples.
 */

#include <stdio.h>

#include "smlm_speech.h"
#include "speech_gsm_made.h"

/* Writes bytes to dir, as the file of a kind and a number; gives 0, or 1 when it cannot. */
static int
write_seed(const char *dir, const char *kind, size_t number, const void *bytes, size_t size)
{
	char path[1024];
	FILE *file;
	size_t written;
	int n = snprintf(path, sizeof(path), "%s/%s_%zu", dir, kind, number);

	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (file = fopen(path, "wb")) == NULL) {
		fprintf(stderr, "fuzz_speech_gsm_seeds: cannot write %s\n", kind);
		return (1);
	}
	written = fwrite(bytes, 1, size, file);
	return (fclose(file) != 0 || written != size);
}

int
main(int argc, char **argv)
{
	int failed = 0;

	if (argc != 2) {
		fprintf(stderr, "usage: fuzz_speech_gsm_seeds DIR\n");
		return (2);
	}
	failed |= write_seed(argv[1], "voice", 0, smlm_gsm_made,
	    (size_t)SMLM_GSM_SOUNDS_VOICE * SMLM_GSM_SOUNDS_BYTES);
	failed |= write_seed(argv[1], "byte_missing", 0, smlm_gsm_made[0],
	    SMLM_GSM_SOUNDS_BYTES - 1);
	failed |= write_seed(argv[1], "frame", 0, smlm_gsm_made[0],
	    SMLM_SPEECH_GSM_FRAME_BYTES);
	for (size_t b = SMLM_GSM_SOUNDS_VOICE - 1; b < SMLM_GSM_SOUNDS_BLOCKS; b++) {
		int16_t said[SMLM_GSM_SOUNDS_SAMPLES];

		for (size_t i = 0; i < SMLM_GSM_SOUNDS_SAMPLES; i++)
			said[i] = smlm_gsm_sound(b * SMLM_GSM_SOUNDS_SAMPLES + i);
		failed |= write_seed(argv[1], "block", b, smlm_gsm_made[b],
		    sizeof(smlm_gsm_made[b]));
		failed |= write_seed(argv[1], "said", b, said, sizeof(said));
	}
	return (failed);
}
