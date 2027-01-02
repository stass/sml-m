/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of the ESP32-S3's speaker includes in its host test. */

#ifdef SMLM_FAKE_ESP32S3_MICROPHONE
#include "../fake_esp32s3_microphone.h"
#else
#include "../fake_esp32s3_i2s.h"
#endif
