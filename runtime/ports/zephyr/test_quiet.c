/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Engines given up in a test on a board: test_quiet.h. */

#include "smlm_zephyr.h"
#include "test_quiet.h"

enum { MARK = 0xa5 };

/*
 * The idle ends by the doorbell or by its wake and by no interrupt alone, so one that ends
 * before its wake was rung for.  The ring may have been for something before the quiet, and
 * the quiet have come unrung since: a test asks at many moments for that.
 */
bool
smlm_test_told_quiet(bool (*quiet)(void))
{
	const uint64_t wake = smlm_zephyr_now() + smlm_zephyr_tick_hz;

	for (;;) {
		smlm_zephyr_doorbell_clear();
		if (quiet())
			return (true);
		smlm_zephyr_idle_until(wake);
		if (smlm_zephyr_now() >= wake)
			return (false);
	}
}

void
smlm_test_mark(void *place, uint32_t size)
{
	__builtin_memset(place, MARK, size);
}

/* Read as it is, whatever the compiler knows of what the test wrote there. */
bool
smlm_test_is_marked(const void *place, uint32_t size)
{
	const volatile uint8_t *const bytes = place;

	for (uint32_t i = 0; i < size; i++)
		if (bytes[i] != MARK)
			return (false);
	return (true);
}
