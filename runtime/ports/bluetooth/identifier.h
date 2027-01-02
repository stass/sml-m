/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Bluetooth's short identifiers.  An identifier is its 16 bytes in the order in
 * which it is written.  Bluetooth gave some of them a short form of two bytes,
 * which means the same.
 */

#ifndef SMLM_BLUETOOTH_IDENTIFIER_H
#define	SMLM_BLUETOOTH_IDENTIFIER_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Whether an identifier has a short form: its third and fourth bytes, a number
 * with the high byte first.
 */
bool	smlm_bluetooth_is_short(const uint8_t identifier[]);

static inline uint8_t
smlm_bluetooth_digit(char digit)
{
	return ((uint8_t)(digit <= '9' ? digit - '0' : digit - 'a' + 10));
}

/* The byte at a place of an identifier that lower-case hexadecimal digits write. */
static inline uint8_t
smlm_bluetooth_identifier_byte(const char *digits, uint32_t at)
{
	return ((uint8_t)(smlm_bluetooth_digit(digits[2 * at]) << 4 |
	    smlm_bluetooth_digit(digits[2 * at + 1])));
}

#endif /* !SMLM_BLUETOOTH_IDENTIFIER_H */
