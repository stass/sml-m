/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The threads of a firmware, held to a list by their names and priorities. */

#ifndef SMLM_ZEPHYR_TEST_THREADS_H
#define	SMLM_ZEPHYR_TEST_THREADS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct smlm_zephyr_listed_thread {
	const char	*name;
	int32_t		 priority;
} smlm_zephyr_listed_thread_t;

/*
 * Whether the threads that there are now are these, none missing and none beside
 * them.  Each is written to the console, and one that is not listed as a failure.
 */
bool	smlm_zephyr_test_threads(const smlm_zephyr_listed_thread_t *list,
	    uint32_t count);

#endif /* !SMLM_ZEPHYR_TEST_THREADS_H */
