/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of the I2C buses includes in its host test (fake_twim.h). */

#ifdef SMLM_FAKE_UARTE
#include "../fake_uarte.h"
#elif defined(SMLM_FAKE_RECORDER)
#include "../fake_recorder.h"
#elif defined(SMLM_FAKE_MICROPHONE)
#include "../fake_microphone.h"
#elif defined(SMLM_FAKE_TOUCH)
#include "../fake_touch.h"
#elif defined(SMLM_FAKE_SPIM)
#include "../fake_spim.h"
#else
#include "../fake_twim.h"
#endif
