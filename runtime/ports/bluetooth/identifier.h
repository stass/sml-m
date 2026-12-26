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

#endif /* !SMLM_BLUETOOTH_IDENTIFIER_H */
