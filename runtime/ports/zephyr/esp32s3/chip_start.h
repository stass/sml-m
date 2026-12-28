/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start of the ready-made firmware decides from the chip's own words: whether
 * the firmware failed in the start before, and whether the board's flash reaches as
 * far as the slot.  Pure.
 */

#ifndef SMLM_ESP32S3_CHIP_START_H
#define SMLM_ESP32S3_CHIP_START_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Whether reason, the number that the chip has for its last reset, is that of the
 * firmware's own watchdog: the second main one, when it resets the digital part.  The
 * first one and the watchdog of the RTC also guard the chip's start from flash, and the
 * second never resets a processor alone.
 */
bool	smlm_esp32s3_failed(uint32_t reason);

/*
 * Whether a flash part with this identity, its maker in the third byte and its kind in
 * the two below, has end bytes or more.  Its lowest byte states the size, by the rule
 * that most makers keep.  A part that did not answer has none.
 */
bool	smlm_esp32s3_flash_reaches(uint32_t identity, uint32_t end);

#endif /* !SMLM_ESP32S3_CHIP_START_H */
