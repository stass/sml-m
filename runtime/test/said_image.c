/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Writes the image of an app of two processes, each of which says its texts in turn
 * and returns, for the comparison of what a process says with the evaluator:
 *
 *	said_image FILE TEXTS TEXTS
 *
 * TEXTS are those of one process, with commas between them: each its bytes in
 * hexadecimal digits, a hyphen for none.  The app's text queue has room for one
 * text of the greatest length.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "smlm_image.h"
#include "timed_programs.h"

/* The slots of a process: the view of a text, and one by which it is built. */
#define	VIA		3u
#define	SLOTS		4u

#define	TEXT_MAX	256u

/* The value of a hexadecimal digit, or 16. */
static uint32_t
digit(char c)
{
	const char *digits = "0123456789abcdef";
	const char *at = c == '\0' ? NULL : strchr(digits, c);

	return (at == NULL ? 16 : (uint32_t)(at - digits));
}

/* The bytes of the text at *at, which then stands behind it; false for no text. */
static bool
read_text(const char **at, uint8_t *text, uint32_t *bytes)
{
	const char *c = *at;

	*bytes = 0;
	if (*c == '-')
		c++;
	else
		for (; digit(c[0]) < 16 && digit(c[1]) < 16 &&
		    *bytes < TEXT_MAX; c += 2)
			text[(*bytes)++] = (uint8_t)(digit(c[0]) << 4 |
			    digit(c[1]));
	*at = c;
	return (*c == '\0' || *c == ',');
}

static bool
speaker(program_t *p, const char *texts)
{
	uint8_t text[TEXT_MAX];
	uint32_t bytes;

	function(p, SLOTS, WORD, 32);
	p->classes[p->class_count - 1].heap_space_bytes = 2048;
	for (;; texts++) {
		if (!read_text(&texts, text, &bytes))
			return (false);
		string_in(p, 0, VIA, text, bytes);
		smlm_op_log(&p->code, 0);
		if (*texts == '\0')
			break;
	}
	smlm_op_ret(&p->code, 0, 1);
	return (true);
}

int
main(int argc, char *argv[])
{
	static uint8_t image[IMAGE_MAX];
	program_t p = { .text_ring_bytes = SMLM_IMAGE_LEAST_TEXT_RING_BYTES };
	size_t size;
	FILE *out;
	bool written;

	if (argc != 4 || !speaker(&p, argv[2]) || !speaker(&p, argv[3])) {
		fputs("usage: said_image FILE TEXTS TEXTS\n", stderr);
		return (1);
	}
	size = image_of(&p, image);
	out = fopen(argv[1], "wb");
	written = out != NULL && fwrite(image, 1, size, out) == size;
	if (out == NULL || fclose(out) != 0 || !written) {
		fprintf(stderr, "said_image: cannot write %s\n", argv[1]);
		return (1);
	}
	return (0);
}
