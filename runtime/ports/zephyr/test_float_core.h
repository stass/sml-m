/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What of the floating-point test a core has of its own: how its
 * FPU's registers are held, and where the library's routines lie.
 */

#ifndef SMLM_ZEPHYR_TEST_FLOAT_CORE_H
#define	SMLM_ZEPHYR_TEST_FLOAT_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "test_source.h"

enum {
	SMLM_ZEPHYR_FLOAT_REGISTERS_MOST = 32,
};

/* How many registers of single precision the FPU has. */
extern const uint32_t	smlm_zephyr_float_registers;

/* How many interruptions have to fall inside the library's routines. */
extern const uint32_t	smlm_zephyr_float_inside;

/*
 * Writes before into the FPU's registers, computes nothing in a loop that lasts
 * long enough for hundreds of interruptions, and stores what the registers hold
 * then.  modes and status are the FPU's modes and flags before and behind it.
 */
typedef struct smlm_zephyr_float_held {
	uint32_t	after[SMLM_ZEPHYR_FLOAT_REGISTERS_MOST];
	uint32_t	modes;
	uint32_t	status;
} smlm_zephyr_float_held_t;

void	smlm_zephyr_float_hold(
	    const uint32_t before[static SMLM_ZEPHYR_FLOAT_REGISTERS_MOST],
	    smlm_zephyr_float_held_t *held);

/*
 * Where the routines lie that the archive's float steps call, but for the
 * multiplication of two reals, in whose place a seed has one that lies elsewhere:
 * ranges, each from its first routine to the start of its last, and how many.
 * What else tells which routines they are is written to the run under name.
 */
size_t	smlm_zephyr_float_routines(const char *name,
	    smlm_zephyr_code_t ranges[static SMLM_ZEPHYR_DISTURBED_CODE]);

#endif /* !SMLM_ZEPHYR_TEST_FLOAT_CORE_H */
