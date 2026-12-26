/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of a Bluetooth characteristic's phone side: any bytes, as a
 * characteristic and a sequence of what a phone, a program and the driver's thread
 * do to it, a phone's requests with whatever offset, count and flags the bytes
 * give.  A model of a few lines is taken along: after each step the state is the
 * model's, a request was served or not as the model says, only a write that was
 * served has signaled, and what is lent has not changed since it was lent.
 */

#ifndef SMLM_FUZZ_CHARACTERISTIC_H
#define	SMLM_FUZZ_CHARACTERISTIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Runs data; false if the characteristic and the model part. */
bool	smlm_fuzz_characteristic(const uint8_t *data, size_t size);

/* The seed corpus. */
typedef struct smlm_fuzz_characteristic_seed {
	const char	*name;
	const uint8_t	*bytes;
	size_t		 size;
} smlm_fuzz_characteristic_seed_t;

enum { SMLM_FUZZ_CHARACTERISTIC_SEEDS = 5 };

extern const smlm_fuzz_characteristic_seed_t
    smlm_fuzz_characteristic_seeds[SMLM_FUZZ_CHARACTERISTIC_SEEDS];

#endif /* !SMLM_FUZZ_CHARACTERISTIC_H */
