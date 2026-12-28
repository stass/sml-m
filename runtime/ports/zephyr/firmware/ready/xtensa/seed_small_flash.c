/* SPDX-License-Identifier: BSD-2-Clause */

/* A flash part of 1 MB, which ends where the slot begins: the emulator has none so small. */

#include <stdint.h>

uint32_t	__wrap_smlm_zephyr_flash_identity(void);

uint32_t
__wrap_smlm_zephyr_flash_identity(void)
{
	return (0xC84014);
}
