/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What a start runs on a board whose slot is RAM.  A loaded program is there for the
 * one start behind the reset that ended its load; every other start runs the program
 * that the firmware's build links in.
 */

#ifndef SMLM_ZEPHYR_RAM_START_H
#define	SMLM_ZEPHYR_RAM_START_H

#include <stdint.h>

#include "smlm_zephyr_ready.h"
#include "start.h"

#ifndef SMLM_SLOT_HOLD_MS
#error "a board whose slot is RAM has a smlm_slot.h of its own, and this is the others'"
#endif

/*
 * number is that of the command whose load ended in this start, or
 * SMLM_SLOT_NO_NUMBER, without which nothing of the slot is read: its bytes may be any,
 * a program among them that nobody loaded for this start.  The slot's state is then
 * none.  With a number a slot without a program gives the firmware's own too; one with
 * a header is this start's, also where its image is damaged and nothing runs.
 */
smlm_ready_start_t	smlm_ready_ram_start(const smlm_zephyr_slot_t *slot,
			    uint32_t number);

#endif /* !SMLM_ZEPHYR_RAM_START_H */
