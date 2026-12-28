/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the reader of an image's section on needs
 * (tools/smlm-inspect/needs_text.h).  An input is what the header says of the
 * section, a byte with the count of classes and one whose low bits say whether
 * it counts settings and states a text queue, and then the section, in an allocation of exactly its
 * size.  The target aborts where a second read, which writes the text, gives
 * another answer than the first, or a refusal says nothing.
 */

#ifndef SMLM_FUZZ_NEEDS_H
#define SMLM_FUZZ_NEEDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define	SMLM_FUZZ_NEEDS_HEAD		2
#define	SMLM_FUZZ_NEEDS_MAX_INPUT	4096

/* Reads the input as above; returns whether it is a section. */
bool	smlm_fuzz_needs(const uint8_t *data, size_t size);

/*
 * Writes an input that is one and returns its size: two classes, the second
 * with one need, whose request has a negative number and a string, a text queue
 * of 512 bytes, and one setting without a request, whose name has a zero byte and
 * a quote.
 */
size_t	smlm_fuzz_needs_sample(uint8_t input[static SMLM_FUZZ_NEEDS_MAX_INPUT]);

/* The entry point of libFuzzer and compatible engines. */
int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#endif
