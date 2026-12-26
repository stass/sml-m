/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of a board's own check of its radio.  An input is a sequence
 * of bindings, each of values that its entry admits: a byte of flags, then for
 * each parameter of its kind a byte that chooses the value, with the bytes of a
 * string behind it.  The strings of a binding are in an allocation of their own
 * size, so a read past them reports.  It aborts where the check breaks a
 * promise:
 *
 *   - each binding is read once;
 *   - a refusal is a rule's number and names a binding of the app judged;
 *   - what is admitted has none of the identifiers that the firmware makes rows
 *     of, no first value longer than its bound, a name without a zero byte,
 *     data only where a process holds it, and packets that fit, all of it asked
 *     here in other words than the check's;
 *   - the answer is the same on a second call.
 */

#ifndef SMLM_FUZZ_BLUETOOTH_CHECK_H
#define	SMLM_FUZZ_BLUETOOTH_CHECK_H

#include <stddef.h>
#include <stdint.h>

#include "bluetooth_bindings.h"

/* The most bindings of an input, one more than a board has places for. */
enum { SMLM_FUZZ_BLUETOOTH_BINDINGS = SMLM_BLUETOOTH_CHARACTERISTIC_PLACES +
    SMLM_BLUETOOTH_ADVERTISEMENT_PLACES + 1 };

/* The most bytes that smlm_fuzz_bluetooth_check_encode() writes. */
enum { SMLM_FUZZ_BLUETOOTH_BYTES = SMLM_FUZZ_BLUETOOTH_BINDINGS *
    (1 + SMLM_STATED_VALUES + SMLM_STATED_BYTES) };

/* What the check answers for the bindings of an input; 0 for none too. */
uint32_t	smlm_fuzz_bluetooth_check(const uint8_t *data, size_t size);

/* Writes the input of a board's bindings and returns its size. */
size_t	smlm_fuzz_bluetooth_check_encode(const smlm_bluetooth_board_t *board,
	    uint8_t out[static SMLM_FUZZ_BLUETOOTH_BYTES]);

int	LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_BLUETOOTH_CHECK_H */
