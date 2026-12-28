/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a test on a board that has no runner says, as lines of text on its console, and
 * how many failures of a run it has told of.
 */

#ifndef SMLM_ZEPHYR_TEST_SAYS_H
#define	SMLM_ZEPHYR_TEST_SAYS_H

#include <stdbool.h>
#include <stdint.h>

/* The failures since the test last set it to 0: a run goes on behind each. */
extern uint32_t	smlm_test_failures;

void	smlm_test_say(const char *text);
void	smlm_test_say_number(uint32_t number);
void	smlm_test_say_value(const char *name, uint32_t value);

/* Counts a failure and says it with a figure.  Answers false. */
bool	smlm_test_fail(const char *what, uint32_t value);

#endif /* !SMLM_ZEPHYR_TEST_SAYS_H */
