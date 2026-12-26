/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* Bluetooth's short identifiers: identifier.h. */

#include "identifier.h"

#include "smlm_bluetooth.h"

/* Whether the bytes are those that lower-case hexadecimal digits write. */
static bool
are_digits(const uint8_t *bytes, const char *digits)
{
	static const char digit[] = "0123456789abcdef";

	for (uint32_t i = 0; digits[2 * i] != '\0'; i++) {
		if (digits[2 * i] != digit[bytes[i] >> 4] ||
		    digits[2 * i + 1] != digit[bytes[i] & 0xF])
			return (false);
	}
	return (true);
}

bool
smlm_bluetooth_is_short(const uint8_t identifier[])
{
	return (identifier[0] == 0 && identifier[1] == 0 &&
	    are_digits(&identifier[4], SMLM_BLUETOOTH_BASE_END));
}
