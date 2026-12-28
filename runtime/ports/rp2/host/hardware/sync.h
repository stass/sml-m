/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * In the place of pico-sdk's header on a host: the mask of every interrupt, which each
 * model of a driver's hardware has.
 */

#ifndef SMLM_RP2_HOST_SYNC_H
#define	SMLM_RP2_HOST_SYNC_H

#include <stdint.h>

uint32_t	save_and_disable_interrupts(void);
void		restore_interrupts(uint32_t before);

#endif /* !SMLM_RP2_HOST_SYNC_H */
