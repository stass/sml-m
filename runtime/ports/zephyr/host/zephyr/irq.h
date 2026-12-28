/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the glue of the I2C buses includes in its host test (fake_twim.h). */

#ifdef SMLM_FAKE_UARTE
#include "../fake_uarte.h"
#else
#include "../fake_twim.h"
#endif
