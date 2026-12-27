/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The figures of the slot's format for the chip that is built for. */

#ifndef SMLM_ZEPHYR_CHIP_SLOT_H
#define	SMLM_ZEPHYR_CHIP_SLOT_H

#include "smlm_slot.h"

#if defined(CONFIG_BOARD_BANGLEJS2)
/* Its slot is RAM, in the board's own header of this name. */
#define	CHIP_SLOT(figure)	SMLM_SLOT_BANGLEJS2_##figure
#define	CHIP_ERASES_FIRST	false
#elif defined(CONFIG_SOC_NRF52840)
#define	CHIP_SLOT(figure)	SMLM_SLOT_NRF52840_##figure
#define	CHIP_ERASES_FIRST	true
#elif defined(CONFIG_SOC_NRF52833)
#define	CHIP_SLOT(figure)	SMLM_SLOT_NRF52833_##figure
#define	CHIP_ERASES_FIRST	true
#elif defined(CONFIG_SOC_NRF54L15)
#define	CHIP_SLOT(figure)	SMLM_SLOT_NRF54L15_##figure
/* Each block of this memory is written over what it held. */
#define	CHIP_ERASES_FIRST	false
#else
#error "the slot's format has no figures for this chip"
#endif

#endif /* !SMLM_ZEPHYR_CHIP_SLOT_H */
