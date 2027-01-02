/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the port's clock includes in its host test (fake_kernel.h). */

#if defined(SMLM_FAKE_ESP32S3_MICROPHONE)
#include "../fake_esp32s3_microphone.h"
#elif defined(SMLM_FAKE_ESP32S3_I2S)
#include "../fake_esp32s3_i2s.h"
#elif defined(SMLM_FAKE_ESP32S3_SPI)
#include "../fake_esp32s3_spi.h"
#elif defined(SMLM_FAKE_TRACED)
#include "../fake_traced.h"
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
#else
#include "../fake_kernel.h"
#endif
