/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of the SPI bus and that of the recorder include in their host tests. */
#ifdef SMLM_FAKE_RECORDER
#include "../fake_recorder.h"
#else
#include "../fake_spim.h"
#endif
