/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What a console includes in its host test: the UART's (fake_uart.h) or USB's. */

#ifdef SMLM_FAKE_UART
#include "../../fake_uart.h"
#else
#include "../../fake_usb.h"
#endif
