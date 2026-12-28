/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm-inspect: what an image holds, as text for a reader.
 *
 *	smlm-inspect IMAGE
 *
 * IMAGE is a file holding an image (container version 1).  The container
 * reader (container.h) finds its sections, and the tool shows the devices and
 * the settings that the image asks for (needs_text.h) and the message
 * descriptors of its schema section (schema_text.h).  It judges nothing a
 * load judges: an image it shows may be refused, by smlm-verify and by a
 * device alike.
 *
 * The exit status is 0 when the text was written, 1 when the image or one of
 * the two sections cannot be read as one, with the reason on standard error and
 * no text, and 2 for a usage error or a file that cannot be read.
 *
 * The image is untrusted input.  Numbers read from it are printed, and
 * names of the format itself; the names in the image and the path in a
 * diagnostic reach the terminal through put_untrusted().
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "container.h"
#include "needs_text.h"
#include "schema_text.h"
#include "section_file.h"

#define	TOOL	"smlm-inspect"

enum {
	SHOWN = 0,
	NOT_READ = 1,
	NO_ANSWER = 2,
};

static int	 show(const uint8_t *image, size_t size);

static int
show(const uint8_t *image, size_t size)
{
	smlm_container_t container;
	smlm_container_section_t quotas, schemas;
	smlm_container_rule_t rule;
	needs_section_t needs;
	schema_fault_t fault;
	const char *what;

	rule = smlm_container_read(image, size, &container);
	if (rule != SMLM_CONTAINER_ACCEPTED) {
		fprintf(stderr, TOOL ": not an image: container rule %d\n",
		    (int)rule);
		return (NOT_READ);
	}
	schemas = smlm_container_section(&container,
	    SMLM_IMAGE_SECTION_KIND_MESSAGE_SCHEMAS);
	if (!schema_text(schemas.bytes, schemas.size, NULL, &fault)) {
		fprintf(stderr, TOOL ": the schema section, word %" PRIu32
		    ": %s\n", fault.word, fault.what);
		return (NOT_READ);
	}
	quotas = smlm_container_section(&container,
	    SMLM_IMAGE_SECTION_KIND_NEEDS_QUOTAS_AND_PROCESS_CLASSES);
	needs = (needs_section_t){ .bytes = quotas.bytes, .size = quotas.size,
	    .class_count = container.process_classes,
	    .speaks = container.speaks, .settings = container.settings };
	if (!needs_text(&needs, NULL, &what)) {
		fprintf(stderr, TOOL ": the section on needs is not laid out "
		    "as one: %s\n", what);
		return (NOT_READ);
	}
	(void)needs_text(&needs, stdout, &what);
	(void)schema_text(schemas.bytes, schemas.size, stdout, &fault);
	if (fflush(stdout) != 0 || ferror(stdout)) {
		fputs(TOOL ": cannot write the text\n", stderr);
		return (NO_ANSWER);
	}
	return (SHOWN);
}

int
main(int argc, char *argv[])
{
	section_file_t file = { .bytes = NULL };
	size_t cap;
	int status;

	if (argc != 2) {
		fputs("usage: " TOOL " IMAGE\n", stderr);
		return (NO_ANSWER);
	}
	if (!image_cap(TOOL, &cap) ||
	    !section_read(TOOL, (untrusted_text_t){ argv[1] }, cap, &file))
		return (NO_ANSWER);
	status = show(file.bytes, file.size);
	free(file.bytes);
	return (status);
}
