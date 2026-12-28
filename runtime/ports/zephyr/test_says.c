/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "smlm_zephyr.h"
#include "test_says.h"

uint32_t smlm_test_failures;

void
smlm_test_say(const char *text)
{
	while (*text != '\0')
		smlm_zephyr_put(*text++);
}

void
smlm_test_say_number(uint32_t number)
{
	char digits[10];
	uint32_t count = 0;

	do {
		digits[count++] = (char)('0' + number % 10);
		number /= 10;
	} while (number > 0);
	while (count > 0)
		smlm_zephyr_put(digits[--count]);
}

void
smlm_test_say_value(const char *name, uint32_t value)
{
	smlm_test_say(name);
	smlm_test_say(": ");
	smlm_test_say_number(value);
	smlm_test_say("\r\n");
}

bool
smlm_test_fail(const char *what, uint32_t value)
{
	smlm_test_failures++;
	smlm_test_say("FAILED, ");
	smlm_test_say_value(what, value);
	return (false);
}
