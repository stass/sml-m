/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Forbidden samples of the container reader, admission and the verifier, each as a
 * whole image with the verdict that its specification derives: what a judge of images
 * is tried on.  They are those of the reader and of the tables of vectors, whole apps of
 * which one of each other kind of refusal (a quota's, a class's, a schema's, an
 * endpoint's) stands for its kind, and one that only the checks at build refuse.
 *
 * Most are written for the test role: in an app the HALT that ends them is refused, and
 * may be before what they are samples of.  Those that call a device are left out, since
 * they rest on a table of kinds of their own (test_devices.c).
 */

#ifndef SMLM_FORBIDDEN_SAMPLES_H
#define	SMLM_FORBIDDEN_SAMPLES_H

#include <stddef.h>
#include <stdint.h>

#include "judge.h"

typedef struct smlm_forbidden {
	const char	*name;
	const uint8_t	*bytes;
	size_t		 size;
	smlm_isa_role_t	 role;		/* in which the verdict is this one */
	smlm_verdict_t	 verdict;	/* of kind SMLM_VERDICT_REFUSED */
} smlm_forbidden_t;

/*
 * Shows visit each sample in turn, with ctx; its bytes are there until visit returns.
 * Returns how many there were.  Out of memory ends the program.
 */
size_t	smlm_each_forbidden(void (*visit)(void *ctx,
	    const smlm_forbidden_t *sample), void *ctx);

#endif /* !SMLM_FORBIDDEN_SAMPLES_H */
