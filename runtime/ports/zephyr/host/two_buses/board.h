/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A board of the ESP32-S3's with both of the chip's I2C controllers, for their test. */

#ifndef SMLM_ZEPHYR_TWO_BUSES_BOARD_H
#define	SMLM_ZEPHYR_TWO_BUSES_BOARD_H

/* What the controller's memory leaves behind the part's address, sent twice. */
enum { SMLM_ZEPHYR_I2C_BUSES = 2, SMLM_ZEPHYR_I2C_ROOM = 30 };

#endif /* !SMLM_ZEPHYR_TWO_BUSES_BOARD_H */
