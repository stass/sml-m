/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the reader of a snapshot
 * (tools/smlm-inspect/snapshot_text.h).  An input is a byte whose low bit says
 * whether the records are given checksums that hold before they are read, since
 * no change of a record that kept its own would be seen, and then the snapshot.
 * It is read with one image, of a few lines and two files.
 */

#ifndef FUZZ_SNAPSHOT_H
#define FUZZ_SNAPSHOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "snapshot_text.h"

#define	SMLM_FUZZ_SNAPSHOT_HEAD		((size_t)1)
#define	SMLM_FUZZ_SNAPSHOT_MAX_INPUT	((size_t)4096)

/*
 * Reads input, and returns whether all of the snapshot was told.  Stops the
 * program when the text holds a byte that is not printable or the end of a line,
 * or when it is not empty where the reader says that it wrote none.
 */
bool	smlm_fuzz_snapshot(const uint8_t *input, size_t size);

/*
 * Writes a sample to out, SMLM_FUZZ_SNAPSHOT_MAX_INPUT bytes: two apps with
 * three processes, one of which waits, one starts again after a fault and one has
 * ended.  Returns its size.
 */
size_t	smlm_fuzz_snapshot_sample(uint8_t *out);

/* The image that the sample's first app runs, valid to the program's end. */
snapshot_image_t	smlm_fuzz_snapshot_image(void);

#endif /* !FUZZ_SNAPSHOT_H */
