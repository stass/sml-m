/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of an nRF52's analog inputs includes in its host test. */
#ifdef SMLM_FAKE_MICROPHONE
#include "../fake_microphone.h"
#else
#include "../fake_converter.h"
#endif
