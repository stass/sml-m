/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What the I2C buses (fake_twim.h) and the UART console include in their host tests. */

#ifdef SMLM_FAKE_TWIM
#include "../fake_twim.h"
#else
#include "../fake_uart.h"
#endif
