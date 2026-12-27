/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* How often the chip has started, and what each start found of constant latency. */

#ifndef TEST_STARTS_H
#define	TEST_STARTS_H

#include <stdint.h>

#define	SMLM_ZEPHYR_LATENCY_NEVER	UINT32_MAX

typedef struct smlm_zephyr_starts {
	/* The starts that this life of the firmware took, and those of the last one. */
	uint32_t	now;
	uint32_t	before;
	/*
	 * The most reads of the chip's status that this life's starts made before it
	 * said constant latency, or SMLM_ZEPHYR_LATENCY_NEVER where one never saw it.
	 */
	uint32_t	latency_reads;
} smlm_zephyr_starts_t;

smlm_zephyr_starts_t	smlm_zephyr_starts(void);

#endif /* !TEST_STARTS_H */
