/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The identifiers of a console that is a service of the firmware's own, for the board
 * that has one, whose smlm_bluetooth.h lists them as text.
 */

#ifndef SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_H
#define	SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_H

#include <stdint.h>

#include "identifier.h"
#include "smlm_bluetooth.h"

/* Gives the bytes of one, in the order in which it is written. */
static inline void
smlm_bluetooth_console_identifier(smlm_bluetooth_console_identifier_t which,
    uint8_t bytes[SMLM_BLUETOOTH_IDENTIFIER_BYTES])
{
	smlm_bluetooth_console_identifier_info_t info = { 0 };

	(void)smlm_bluetooth_console_identifier_lookup((uint32_t)which, &info);
	for (uint32_t i = 0; i < SMLM_BLUETOOTH_IDENTIFIER_BYTES; i++)
		bytes[i] = smlm_bluetooth_identifier_byte(info.identifier, i);
}

#endif /* !SMLM_BLUETOOTH_CONSOLE_IDENTIFIER_H */
