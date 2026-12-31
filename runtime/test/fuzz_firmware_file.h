/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */
/*
 * The fuzz target of what smlm install judges (firmware_file.h): the list of digests
 * beside a T-Deck's file, and what the file says of itself.  An input's first byte has
 * the flags.  With SMLM_FUZZ_FIRMWARE_FILE_CHANGED the file's first
 * SMLM_FUZZ_FIRMWARE_FILE_HEAD bytes follow, and then its identity line as far as its
 * end.  The rest is the list, in which each SMLM_FUZZ_FIRMWARE_FILE_DIGEST stands for
 * the digest of the file as it is then.
 *
 * The promises: the verdict on the list is that of a reading of its own here; a file is
 * good only if its list has its digest, the chip would start it from a T-Deck's flash
 * and it says that it is for a T-Deck; and no other is handed on.  A broken one ends the
 * process by abort().
 */

#ifndef SMLM_FUZZ_FIRMWARE_FILE_H
#define SMLM_FUZZ_FIRMWARE_FILE_H

#include <stddef.h>
#include <stdint.h>

/* The file's name in its list, and the identity line of an unchanged one. */
#define	SMLM_FUZZ_FIRMWARE_FILE_NAME		"smlmicro-0.1-t-deck.bin"
#define	SMLM_FUZZ_FIRMWARE_FILE_IDENTITY	"smlmicro 00000002 0.1 T-Deck\n"

enum {
	SMLM_FUZZ_FIRMWARE_FILE_CHANGED = 1,
	/* The file is a byte short. */
	SMLM_FUZZ_FIRMWARE_FILE_SHORT = 2,
	SMLM_FUZZ_FIRMWARE_FILE_HEAD = 16,
	SMLM_FUZZ_FIRMWARE_FILE_DIGEST = '#',
};

/* The first bytes of an unchanged file, as far as they are judged. */
extern const uint8_t
    smlm_fuzz_firmware_file_head[SMLM_FUZZ_FIRMWARE_FILE_HEAD];

/* Runs one input; the value is libFuzzer's, always 0. */
int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_FIRMWARE_FILE_H */
