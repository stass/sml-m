/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of the ESP32-S3 includes in its host tests. */

#if defined(SMLM_FAKE_ESP32S3_MICROPHONE)
#include "../../../fake_esp32s3_microphone.h"
#elif defined(SMLM_FAKE_ESP32S3_I2S)
#include "../../../fake_esp32s3_i2s.h"
#elif defined(SMLM_FAKE_ESP32S3_SPI)
#include "../../../fake_esp32s3_spi.h"
#else
#include "../../../fake_esp32s3_i2c.h"
#endif
