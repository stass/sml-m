/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The start's two questions to the chip (chip_start.h).  Seeds:
 * SMLM_ESP32S3_SEED_FIRST_WATCHDOG takes the first main watchdog's reset for the
 * firmware's, and SMLM_ESP32S3_SEED_ANY_FLASH has every part reach the slot.
 */

#include "chip_start.h"

/* Main watchdog 1 resets the digital part. */
#ifndef SMLM_ESP32S3_SEED_FIRST_WATCHDOG
enum { OWN_WATCHDOG = 0x08 };
#else
enum { OWN_WATCHDOG = 0x07 };
#endif

/*
 * The byte of the size is its power of two, up to 32 MB.  From 64 MB on the makers
 * count in decimal digits, so that 0x20 follows 0x19.  A maker that counts on in
 * another way has its part taken for a smaller one or for none, which starts no
 * program and says so.
 */
enum {
	LAST_IN_A_ROW = 0x19,
	DIGITS_LEFT_OUT = 6,
	WORD_BITS = 32,
};

bool
smlm_esp32s3_failed(uint32_t reason)
{
	return (reason == OWN_WATCHDOG);
}

bool
smlm_esp32s3_flash_reaches(uint32_t identity, uint32_t end)
{
#ifndef SMLM_ESP32S3_SEED_ANY_FLASH
	const uint32_t kind = identity & 0xFFFF;
	uint32_t power = identity & 0xFF;

	if (kind == 0 || kind == 0xFFFF)
		return (false);
	if (power > LAST_IN_A_ROW)
		power -= DIGITS_LEFT_OUT;
	return (power < WORD_BITS && UINT32_C(1) << power >= end);
#else
	(void)identity;
	(void)end;
	return (true);
#endif
}
