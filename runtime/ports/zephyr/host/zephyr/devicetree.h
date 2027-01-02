/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the I2C buses (fake_twim.h), the serial line (fake_uarte.h), the SPI bus
 * (fake_spim.h), the recorder of timed pulses (fake_recorder.h), the UART console and the
 * Bangle.js 2's slot include in their host tests.
 */

#if defined(SMLM_FAKE_ESP32S3_MICROPHONE)
#include "../fake_esp32s3_microphone.h"
#elif defined(SMLM_FAKE_ESP32S3_I2S)
#include "../fake_esp32s3_i2s.h"
#elif defined(SMLM_FAKE_ESP32S3_SPI)
#include "../fake_esp32s3_spi.h"
#elif defined(SMLM_FAKE_ESP32S3_I2C)
#include "../fake_esp32s3_i2c.h"
#elif defined(SMLM_FAKE_TWIM)
#include "../fake_twim.h"
#elif defined(SMLM_FAKE_UARTE)
#include "../fake_uarte.h"
#elif defined(SMLM_FAKE_RECORDER)
#include "../fake_recorder.h"
#elif defined(SMLM_FAKE_WAVES)
#include "../fake_waves.h"
#elif defined(SMLM_FAKE_MICROPHONE)
#include "../fake_microphone.h"
#elif defined(SMLM_FAKE_TOUCH)
#include "../fake_touch.h"
#elif defined(SMLM_FAKE_CONVERTER)
#include "../fake_converter.h"
#elif defined(SMLM_FAKE_SPIM)
#include "../fake_spim.h"
#elif defined(SMLM_FAKE_ENTROPY)
#include "../fake_entropy.h"
#elif defined(CONFIG_BOARD_BANGLEJS2)
#include "../fake_banglejs2_ram.h"
#else
#include "../fake_uart.h"
#endif
