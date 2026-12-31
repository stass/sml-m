/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 *	page_forbidden DIR
 *
 * Writes each forbidden sample (forbidden_samples.h) that has bytes as an image to
 * DIR/N.img, and to DIR/list a line for each: N, the role in which it is judged, app or
 * test, the sample's name and the words on the verdict that it has to have, parted by
 * tabs.
 */

#include <stdbool.h>
#include <stdio.h>

#include "file_sink.h"
#include "forbidden_samples.h"
#include "verdict_words.h"

typedef struct output {
	const char	*directory;
	FILE		*list;
	size_t		 count;
	bool		 failed;
} output_t;

static void
put(void *ctx, const smlm_forbidden_t *sample)
{
	output_t *out = ctx;
	char path[1024];
	FILE *image;
	int n;

	/* No bytes are no program to the board. */
	if (sample->size == 0)
		return;
	n = snprintf(path, sizeof(path), "%s/%zu.img", out->directory, out->count);
	image = n < 0 || (size_t)n >= sizeof(path) ? NULL : fopen(path, "wb");
	if (image == NULL ||
	    fwrite(sample->bytes, 1, sample->size, image) != sample->size)
		out->failed = true;
	if (image != NULL && fclose(image) != 0)
		out->failed = true;
	fprintf(out->list, "%zu\t%s\t%s\t", out->count,
	    sample->role == SMLM_ISA_ROLE_APP ? "app" : "test", sample->name);
	verdict_say(file_sink(out->list), &sample->verdict);
	fputc('\n', out->list);
	out->count++;
}

int
main(int argc, char *argv[])
{
	output_t out = { .directory = argv[1] };
	char path[1024];
	int n;

	if (argc != 2) {
		fputs("usage: page_forbidden DIR\n", stderr);
		return (2);
	}
	n = snprintf(path, sizeof(path), "%s/list", out.directory);
	if (n < 0 || (size_t)n >= sizeof(path) ||
	    (out.list = fopen(path, "w")) == NULL) {
		fputs("page_forbidden: cannot write the list\n", stderr);
		return (1);
	}
	(void)smlm_each_forbidden(put, &out);
	out.failed |= ferror(out.list) != 0;
	if (fclose(out.list) != 0 || out.failed) {
		fputs("page_forbidden: cannot write the samples\n", stderr);
		return (1);
	}
	return (0);
}
