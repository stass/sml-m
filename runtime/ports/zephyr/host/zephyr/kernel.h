/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the port's clock includes in its host test (fake_kernel.h). */

#ifdef SMLM_FAKE_RECORDER
#include "../fake_recorder.h"
#elif defined(SMLM_FAKE_SPIM)
#include "../fake_spim.h"
#else
#include "../fake_kernel.h"
#endif
