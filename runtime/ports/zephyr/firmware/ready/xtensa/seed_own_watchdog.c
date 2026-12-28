/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * A start whose reset the firmware's own watchdog made, by the number that the chip has
 * for it.  The emulator records no reset by a watchdog.
 */

#include <stdint.h>

uint32_t	__wrap_smlm_zephyr_reset_reason(void);

uint32_t
__wrap_smlm_zephyr_reset_reason(void)
{
	return (0x08);
}
