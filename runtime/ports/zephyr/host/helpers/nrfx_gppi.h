/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of the serial line includes in its host test (fake_uarte.h). */

#ifdef SMLM_FAKE_MICROPHONE
#include "../fake_microphone.h"
#elif defined(SMLM_FAKE_TOUCH)
#include "../fake_touch.h"
#else
#include "../fake_uarte.h"
#endif
