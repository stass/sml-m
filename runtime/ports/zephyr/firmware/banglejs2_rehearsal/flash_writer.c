/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The writer of the rehearsal, which no firmware of the watch has: a write of a word and
 * an erase of a page, each for one of two pages of flash that nothing uses.  The pages
 * lie behind the firmware and far below the Dongle's own loader, one in each half that
 * the first code closes.
 *
 * Each function has its page as a constant, so that the check of the linked file reads
 * every address that flash or its controller is given.  Interrupts are masked while
 * the controller takes writes, and a fault ends in a reset, which shuts it.
 *
 * Zephyr has the processor's memory protection refuse every store to flash, in front
 * of the chip's own.  A write is to meet the chip's, so the processor's is off for it.
 */

#include <stdint.h>

#include <mdk/nrf.h>

#include "flash_writer.h"

#define	INLINE	static inline __attribute__((always_inline))

INLINE void
write_word(uint32_t page)
{
	const uint32_t protects = MPU->CTRL;

	__disable_irq();
	MPU->CTRL = 0;
	__DSB();
	__ISB();
	NRF_NVMC->CONFIG = NVMC_CONFIG_WEN_Wen;
	__DSB();
	*(volatile uint32_t *)page = 0;
	__DSB();
	while (NRF_NVMC->READY != NVMC_READY_READY_Ready)
		;
	NRF_NVMC->CONFIG = NVMC_CONFIG_WEN_Ren;
	__DSB();
	MPU->CTRL = protects;
	__DSB();
	__ISB();
	__enable_irq();
}

INLINE void
erase_page(uint32_t page)
{
	__disable_irq();
	NRF_NVMC->CONFIG = NVMC_CONFIG_WEN_Een;
	__DSB();
	NRF_NVMC->ERASEPAGE = page;
	__DSB();
	while (NRF_NVMC->READY != NVMC_READY_READY_Ready)
		;
	NRF_NVMC->CONFIG = NVMC_CONFIG_WEN_Ren;
	__DSB();
	__enable_irq();
}

void
smlm_rehearsal_write_lower(void)
{
	write_word(SMLM_REHEARSAL_LOWER_PAGE);
}

void
smlm_rehearsal_erase_lower(void)
{
	erase_page(SMLM_REHEARSAL_LOWER_PAGE);
}

void
smlm_rehearsal_write_upper(void)
{
	write_word(SMLM_REHEARSAL_UPPER_PAGE);
}

void
smlm_rehearsal_erase_upper(void)
{
	erase_page(SMLM_REHEARSAL_UPPER_PAGE);
}
