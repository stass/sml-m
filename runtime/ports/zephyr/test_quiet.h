/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a test on a board asks of a driver whose engine is given up: that the port tells
 * of its quiet, and that nothing writes the engine's memory from then on.
 */

#ifndef SMLM_ZEPHYR_TEST_QUIET_H
#define	SMLM_ZEPHYR_TEST_QUIET_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Sleeps until quiet says so, as a host does that gives an engine up: false where nothing
 * rang for it within a second.
 */
bool	smlm_test_told_quiet(bool (*quiet)(void));

/* Fills memory with a mark, and tells whether every byte of it still has that. */
void	smlm_test_mark(void *place, uint32_t size);
bool	smlm_test_is_marked(const void *place, uint32_t size);

#endif /* !SMLM_ZEPHYR_TEST_QUIET_H */
