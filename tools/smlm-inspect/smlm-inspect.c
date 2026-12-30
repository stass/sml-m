/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * smlm-inspect: what an image or a snapshot of an engine holds, as text for a
 * reader.
 *
 *	smlm-inspect IMAGE
 *	smlm-inspect --snapshot SNAPSHOT [IMAGE ...]
 *
 * IMAGE is a file holding an image (container version 1).  The container
 * reader (container.h) finds its sections, and the tool shows the devices and
 * the settings that the image asks for (needs_text.h) and the message
 * descriptors of its schema section (schema_text.h).  It judges nothing a
 * load judges: an image it shows may be refused, by smlm-verify and by a
 * device alike.
 *
 * SNAPSHOT is a file with the bytes that smlm_snapshot() wrote, whatever follows
 * them.  The tool shows its records (snapshot_text.h), with the functions and the
 * lines of the IMAGEs whose code its apps run.
 *
 * The exit status is 0 when the text was written, 1 when the image or one of
 * the two sections cannot be read as one, with the reason on standard error and
 * no text, or where a part of a snapshot is damaged or missing though the
 * snapshot does not say that it was left out, and 2 for a usage error or a file that
 * cannot be read.
 *
 * Both are untrusted input.  Numbers read from it are printed, and
 * names of the format itself; the names in the image and the path in a
 * diagnostic reach the terminal through put_untrusted().
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "container.h"
#include "needs_text.h"
#include "schema_text.h"
#include "section_file.h"
#include "snapshot_text.h"

#define	TOOL	"smlm-inspect"

/* The bytes of a file that are read as a snapshot, of some 6,000 processes. */
#define	SNAPSHOT_CAP	((size_t)1 << 20)

enum {
	SHOWN = 0,
	NOT_READ = 1,
	NO_ANSWER = 2,
};

/* status, once the text has reached standard output. */
static int
written(int status)
{
	if (fflush(stdout) != 0 || ferror(stdout)) {
		fputs(TOOL ": cannot write the text\n", stderr);
		return (NO_ANSWER);
	}
	return (status);
}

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
	return (written(SHOWN));
}

/* Shows the snapshot in the file at path, whose apps may run the count images. */
static int
show_snapshot(const char *path, char *const paths[], size_t count)
{
	section_file_t snapshot = { .bytes = NULL }, *files;
	snapshot_image_t *images;
	int status = NO_ANSWER;
	size_t cap, read = 0;

	files = calloc(count + 1, sizeof(*files));
	images = calloc(count + 1, sizeof(*images));
	if (files == NULL || images == NULL) {
		fputs(TOOL ": no memory\n", stderr);
		goto done;
	}
	if (!image_cap(TOOL, &cap) || !section_read(TOOL,
	    untrusted_string(path), SNAPSHOT_CAP + 1, &snapshot))
		goto done;
	if (snapshot.size > SNAPSHOT_CAP) {
		snapshot.size = SNAPSHOT_CAP;
		fprintf(stderr, TOOL ": only the first %zu bytes of the file "
		    "are read\n", SNAPSHOT_CAP);
	}
	for (; read < count; read++) {
		if (!section_read(TOOL, untrusted_string(paths[read]), cap,
		    &files[read]))
			goto done;
		if (!snapshot_image_read(&images[read], paths[read],
		    files[read].bytes, files[read].size)) {
			fputs(TOOL ": not an image: ", stderr);
			put_untrusted(stderr, untrusted_string(paths[read]));
			fputc('\n', stderr);
			goto done;
		}
	}
	switch (snapshot_text(stdout, snapshot.bytes, snapshot.size, images,
	    count)) {
	case SNAPSHOT_TOLD:
		status = written(SHOWN);
		break;
	case SNAPSHOT_TOLD_IN_PART:
		status = written(NOT_READ);
		break;
	case SNAPSHOT_NONE:
		fputs(TOOL ": no record of a snapshot is in the file, or none "
		    "that is not damaged\n", stderr);
		status = NOT_READ;
		break;
	case SNAPSHOT_OF_ANOTHER_FORMAT:
		fputs(TOOL ": the snapshot is of a format that this tool does "
		    "not read: use the one of the release that its firmware "
		    "is from\n", stderr);
		status = NOT_READ;
		break;
	}
done:
	for (size_t i = 0; files != NULL && i < count; i++)
		free(files[i].bytes);
	free(snapshot.bytes);
	free(files);
	free(images);
	return (status);
}

int
main(int argc, char *argv[])
{
	section_file_t file = { .bytes = NULL };
	size_t cap;
	int status;

	if (argc >= 3 && strcmp(argv[1], "--snapshot") == 0)
		return (show_snapshot(argv[2], argv + 3, (size_t)argc - 3));
	if (argc != 2 || strncmp(argv[1], "--", 2) == 0) {
		fputs("usage: " TOOL " IMAGE\n"
		    "       " TOOL " --snapshot SNAPSHOT [IMAGE ...]\n", stderr);
		return (NO_ANSWER);
	}
	if (!image_cap(TOOL, &cap) ||
	    !section_read(TOOL, untrusted_string(argv[1]), cap, &file))
		return (NO_ANSWER);
	status = show(file.bytes, file.size);
	free(file.bytes);
	return (status);
}
