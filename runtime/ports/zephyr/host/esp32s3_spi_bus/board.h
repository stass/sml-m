/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board of the test of the ESP32-S3's SPI controller, with its fastest clock and with
 * one pad of a PWM channel, which no board of the chip has.
 */

#ifndef SMLM_ZEPHYR_ESP32S3_SPI_BUS_BOARD_H
#define	SMLM_ZEPHYR_ESP32S3_SPI_BUS_BOARD_H

#include <stdbool.h>
#include <stdint.h>

enum { SMLM_ZEPHYR_SPI_CLOCK = 40, SMLM_ZEPHYR_SPI_OUT = 41, SMLM_ZEPHYR_SPI_IN = 38 };
enum { SMLM_ZEPHYR_SPI_SLOWEST = 125000, SMLM_ZEPHYR_SPI_FASTEST = 40000000 };

static inline bool
smlm_zephyr_has_channel(uint32_t pad)
{
	return (pad == CHANNEL_PAD);
}

#endif /* !SMLM_ZEPHYR_ESP32S3_SPI_BUS_BOARD_H */
