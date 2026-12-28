/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * Two faults of one firmware.  The engine thread writes into the bytes of its stack that
 * the bound leaves free, which its next feed of the watchdog has to see.  And a function
 * that no start calls erases flash, which the check of the linked firmware has to refuse.
 */

#include <esp_rom_spiflash.h>
#include <zephyr/kernel.h>

void	__real_smlm_zephyr_usb_start(void);
void	__wrap_smlm_zephyr_usb_start(void);
void	smlm_seed_erases(void);

void
__wrap_smlm_zephyr_usb_start(void)
{
	volatile uint8_t *const lowest =
	    (volatile uint8_t *)k_current_get()->stack_info.start;

	lowest[100] = 0;
	__real_smlm_zephyr_usb_start();
}

void
smlm_seed_erases(void)
{
	(void)esp_rom_spiflash_erase_sector(0);
}
