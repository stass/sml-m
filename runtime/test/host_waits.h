/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A host that has given its engine up and waits until a unit is quiet, for the tests of
 * the drivers.  It reads the quiet as it begins to wait, and from then on once for each
 * ring of the doorbell: it sleeps on beside a unit that rang before it was quiet and not
 * behind that.
 */

#ifndef SMLM_HOST_WAITS_H
#define	SMLM_HOST_WAITS_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
	bool	(*quiet)(void);		/* the unit's */
	bool	knows;			/* that the unit is quiet, by the last reading */
} smlm_host_waits_t;

/* The wait begins, or the doorbell rings.  Answers whether the unit is quiet. */
static inline bool
smlm_host_reads(smlm_host_waits_t *host)
{
	host->knows = host->quiet();
	return (host->knows);
}

/* Ends the test where it does not, for a test that goes on in the unit's memory. */
static inline void
smlm_host_has_to_know(const smlm_host_waits_t *host)
{
	if (host->knows)
		return;
	(void)fprintf(stderr, "the host sleeps on: %s\n", host->quiet() ?
	    "no ring told of the quiet" : "the unit is not quiet");
	exit(EXIT_FAILURE);
}

#endif /* !SMLM_HOST_WAITS_H */
