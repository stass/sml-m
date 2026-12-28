/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The lock of the port's units, and the turns that stand: unit_turn.h. */

#include "hardware/sync.h"

#include "unit_turn.h"

volatile uint32_t smlm_rp2_turns[SMLM_RP2_TURNS];

uint32_t
smlm_rp2_unit_lock(smlm_bus_t *unit)
{
	(void)unit;
	return (save_and_disable_interrupts());
}

void
smlm_rp2_unit_unlock(smlm_bus_t *unit, uint32_t before)
{
	(void)unit;
	restore_interrupts(before);
}

/*
 * The beginning is read first, so that a turn that begins between the two is not taken
 * for one that is still to come, whose age would be a lap.
 */
bool
smlm_rp2_turn_stands(void)
{
	for (uint32_t i = 0; i < SMLM_RP2_TURNS; i++) {
		const uint32_t began = smlm_rp2_turns[i];

		if (began != 0 && (uint32_t)smlm_rp2_now_us() - began >=
		    SMLM_RP2_TURN_STANDS_US)
			return (true);
	}
	return (false);
}
