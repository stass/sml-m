/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the store's readers.  An input is a mode, the greatest length of a
 * value's line, and the slots of a range from its first on; what is missing is erased.
 * In the one mode the slots are as they stand, in the other each has its format and its
 * check made right, so that the input's bytes lie behind them.
 *
 * It checks that each slot is judged as an independent reader judges it, that a value is
 * handed the first entry of its key or nothing, that a save is byte for byte what an
 * independent writer makes, and that a start over the range with a save behind it names
 * operations within the range alone and is read by the next start.  A broken promise
 * aborts, which a fuzzing engine reports as a crash.
 */

#ifndef SMLM_FUZZ_STORE_H
#define	SMLM_FUZZ_STORE_H

#include <stddef.h>
#include <stdint.h>

/* The first byte of an input; any other is taken as the second. */
enum {
	SMLM_FUZZ_STORE_AS_IT_IS,
	SMLM_FUZZ_STORE_SEALED,
};

void	smlm_fuzz_store(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_STORE_H */
