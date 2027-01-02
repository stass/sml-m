/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio in a board's table: its unit, which occupies no pad and whose check judges
 * the characteristics and the advertisement together, and its two entries.  Only a
 * firmware with the radio's driver, SMLM_ZEPHYR_BLUETOOTH, has the entries.
 */

#ifndef SMLM_ZEPHYR_BOARD_RADIO_H
#define	SMLM_ZEPHYR_BOARD_RADIO_H

#ifdef SMLM_ZEPHYR_BLUETOOTH

#include "bluetooth.h"
#include "board_messages.h"
#include "check.h"

#ifdef SMLM_ZEPHYR_MESSAGES
#define	SMLM_ZEPHYR_MESSAGES_ENTRIES(unit)	SMLM_MESSAGES_ENTRY(unit),
#else
#define	SMLM_ZEPHYR_MESSAGES_ENTRIES(unit)
#endif

#define	SMLM_ZEPHYR_RADIO_UNIT	{ .pin_count = 0, .check = smlm_bluetooth_check }
#define	SMLM_ZEPHYR_RADIO_ENTRIES(unit)					\
	SMLM_BLUETOOTH_CHARACTERISTIC_ENTRY(unit),			\
	SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(unit),			\
	SMLM_ZEPHYR_MESSAGES_ENTRIES(unit)

#else

#define	SMLM_ZEPHYR_RADIO_UNIT	{ .pin_count = 0 }
#define	SMLM_ZEPHYR_RADIO_ENTRIES(unit)

#endif

#endif /* !SMLM_ZEPHYR_BOARD_RADIO_H */
