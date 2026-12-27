/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start leaves for the firmware: the reasons of the reset, in one word
 * that startup keeps.  This chip has no record that outlives a reset, since
 * its boot ROM's loader erases all of SRAM, so a firmware says over its
 * console what another chip's leaves in a witness, and a mark or a value has
 * no reader.
 */

#ifndef SMLM_CHIP_START_RECORD_H
#define SMLM_CHIP_START_RECORD_H

#include <stdint.h>

/*
 * The watchdog's reason register, whose bits are the lowest two, with those
 * of the power manager's register that name what reset the chip last, bit 16
 * and up.
 */
extern uint32_t smlm_rp2350_reset_reason;

static inline uint32_t
smlm_chip_reset_reason(void)
{
	return (smlm_rp2350_reset_reason);
}

static inline void
smlm_chip_record_value([[maybe_unused]] uint32_t value)
{
}

static inline void
smlm_chip_record_progress([[maybe_unused]] uint32_t mark)
{
}

#endif
