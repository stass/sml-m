/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The hand on the button of the board whose slot is RAM, and what tells it something:
 * the motor.  A hold of SMLM_SLOT_HOLD_MS is told by a buzz, and the release behind it
 * opens a load start, which nothing else does.  Whoever holds on is taken to the
 * maker's loader by the watchdog, which is not fed meanwhile.
 *
 * A pass is called from the firmware's loop, on the engine thread, and answers by when
 * the next one is due, in ticks.
 */

#ifndef SMLM_ZEPHYR_HAND_H
#define	SMLM_ZEPHYR_HAND_H

#include <stdint.h>

#include "restart.h"

/*
 * In a normal start, in place of the watchdog's feed, which is part of it: the button
 * is what the feed read.  Restarts the board by restart where a hold ends that opens a
 * load start.
 */
uint64_t	smlm_ready_hand_pass(const smlm_restart_t *restart);

/* In a load start: buzzes twice once the board listens, and times no hold. */
uint64_t	smlm_ready_listening_pass(bool listens);

#endif /* !SMLM_ZEPHYR_HAND_H */
