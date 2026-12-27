/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a firmware of the Bangle.js 2 must not hold, a function for each: the check of
 * the linked file has to refuse the smallest program with any one of them.
 */

#include <stdint.h>

#include <mdk/nrf.h>

#include "banglejs2.h"

void	seed_early_call(void);
void	seed_feed(void);
void	seed_second_feed(void);
void	seed_watchdog_period(void);
void	seed_erase_page(void);
void	seed_erase_all(void);
void	seed_erase_configuration(void);
void	seed_enable_writes(void);
void	seed_deepest_sleep(void);
void	seed_deepest_sleep_by_argument(void);
void	seed_clock_source(void);
void	seed_controller_by_sum(void);
void	seed_controller_in_a_table(void);
void	seed_bluetooth_stack(void);

/* Called before the first code. */
void
seed_early_call(void)
{
	__NOP();
}

/* In a program that is to feed never. */
void
seed_feed(void)
{
	smlm_banglejs2_feed();
}

void
seed_second_feed(void)
{
	smlm_banglejs2_feed();
	NRF_WDT->RR[0] = WDT_RR_RR_Reload;
}

void
seed_watchdog_period(void)
{
	NRF_WDT->CRV = UINT32_MAX;
}

void
seed_erase_page(void)
{
	NRF_NVMC->ERASEPAGE = 0x26000;
}

void
seed_erase_all(void)
{
	NRF_NVMC->ERASEALL = 1;
}

void
seed_erase_configuration(void)
{
	NRF_NVMC->ERASEUICR = 1;
}

void
seed_enable_writes(void)
{
	NRF_NVMC->CONFIG = NVMC_CONFIG_WEN_Wen;
}

void
seed_deepest_sleep(void)
{
	NRF_POWER->SYSTEMOFF = 1;
}

__attribute__((noipa)) static void
switch_the_chip_off(NRF_POWER_Type *power)
{
	power->SYSTEMOFF = 1;
}

/* The address of the register is formed in no one function. */
void
seed_deepest_sleep_by_argument(void)
{
	switch_the_chip_off(NRF_POWER);
	__NOP();
}

void
seed_clock_source(void)
{
	NRF_CLOCK->LFCLKSRC = CLOCK_LFCLKSRC_SRC_RC;
}

/* The address comes from another peripheral's, as a compiler may make it. */
void
seed_controller_by_sum(void)
{
	uint32_t address = NRF_RTC1_BASE;

	__asm__ volatile ("add.w %0, %0, #0xd000" : "+r" (address));
	((NRF_NVMC_Type *)address)->CONFIG = NVMC_CONFIG_WEN_Wen;
}

/* The address is a constant of a table, as a driver's configuration has it. */
void
seed_controller_in_a_table(void)
{
	static NRF_NVMC_Type *const volatile controllers[] = { NRF_NVMC };

	controllers[0]->CONFIG = NVMC_CONFIG_WEN_Wen;
}

void
seed_bluetooth_stack(void)
{
	__asm__ volatile ("svc #0x10" : : : "r0", "memory");
}
