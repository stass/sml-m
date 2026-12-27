/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The RP2350's part of the fault record (fault.h) of a test firmware. */

#ifndef SMLM_FAULT_PORT_H
#define SMLM_FAULT_PORT_H

#include "Include/RP2350.h"

/* The core's header that pico-sdk has names the bit for secure builds alone. */
#ifndef SCB_SFSR_SFARVALID_Msk
#define SCB_SFSR_SFARVALID_Msk	(1ul << 6)
#endif

#define SMLM_FAULT_STACK_LIMIT	smlm_rp2350_fault_stack_limit
#define SMLM_FAULT_STACK_TOP	smlm_rp2350_fault_stack_top
#define SMLM_FAULT_MAIN_LIMIT	smlm_rp2040_stack_limit
#define SMLM_FAULT_MAIN_TOP	smlm_rp2040_stack_top

#endif
