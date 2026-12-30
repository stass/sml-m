/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a snapshot of an engine says, as text for a reader: each app, and of each
 * of its processes what it did, where in the source, what it had in use and how
 * the one before it ended.
 *
 * The bytes are untrusted, and so are the images that name the source.  A record
 * is shown only when its checksum holds, and the bytes between two such records
 * are told of as damaged.  A checksum is no proof of where a record comes from:
 * a number in it that has no meaning is shown as that number.
 */

#ifndef SMLM_SNAPSHOT_TEXT_H
#define SMLM_SNAPSHOT_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "fault_words.h"

/*
 * An image that an app of the snapshot may run: its file, for the reader; what
 * it says of its source, which names nothing where it was built without or where a
 * name is longer than any that a compiler gives; and the
 * size and the checksum of its code, by which an app is known to run it.
 */
typedef struct snapshot_image {
	const char	*path_untrusted;
	fault_image_t	source;
	bool		lines_refused;	/* it has some, which cannot be read */
	uint32_t	code_bytes;
	uint32_t	code_sum;
} snapshot_image_t;

/*
 * Reads the size bytes at image, which stay the caller's and unchanged for as
 * long as *out is used.  False when they are not an image.
 */
bool	snapshot_image_read(snapshot_image_t *out, const char *path_untrusted,
    const uint8_t *image, size_t size);

typedef enum snapshot_told {
	/* All that the snapshot holds is shown, and what was left out is said. */
	SNAPSHOT_TOLD = 1,
	/*
	 * What is not damaged is shown, and where the damage lies, or what is
	 * missing though the snapshot does not say that it was left out.
	 */
	SNAPSHOT_TOLD_IN_PART,
	/* No record is in the bytes.  Nothing is written. */
	SNAPSHOT_NONE,
	/* It is of a format that this tool does not read.  Nothing is written. */
	SNAPSHOT_OF_ANOTHER_FORMAT,
} snapshot_told_t;

/* Writes what the size bytes at bytes say to to. */
snapshot_told_t	snapshot_text(FILE *to, const uint8_t *bytes, size_t size,
    const snapshot_image_t *images, size_t image_count);

#endif /* !SMLM_SNAPSHOT_TEXT_H */
