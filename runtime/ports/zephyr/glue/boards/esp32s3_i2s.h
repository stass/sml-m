/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the two users of the ESP32-S3's I2S units share, the transmitter (esp32s3_i2s.c) and the
 * receiver (esp32s3_microphone.c): their clock, and pads that show a signal of a unit or stand
 * low.
 */

#ifndef SMLM_ZEPHYR_ESP32S3_I2S_H
#define	SMLM_ZEPHYR_ESP32S3_I2S_H

#include <hal/gpio_ll.h>
#include <hal/i2s_ll.h>
#include <soc/gpio_sig_map.h>

#include "smlm_zephyr.h"

/* 160 MHz / (39 + 1/16) is 4.096 MHz, 256 periods for each of 16,000 frames a second. */
static const hal_utils_clk_div_t smlm_esp32s3_i2s_clock = { .integer = 39, .denominator = 16,
	.numerator = 1 };

static inline void
smlm_esp32s3_show(uint32_t pad, uint32_t signal)
{
	gpio_ll_set_output_signal_matrix_source(&GPIO, pad, signal, false);
}

/* An output that is low, and shows a signal once it is given one. */
static inline void
smlm_esp32s3_take(uint32_t pad)
{
	smlm_zephyr_pin_drive(pad, false);
	gpio_ll_set_output_enable_ctrl(&GPIO, (uint8_t)pad, false, false);
}

#endif /* !SMLM_ZEPHYR_ESP32S3_I2S_H */
