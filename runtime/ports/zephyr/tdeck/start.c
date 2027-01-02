/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the T-Deck's parts need before anything else of the firmware's touches them.  Two
 * rules make the order.  No pad is driven high toward a part that has no supply, which
 * would feed the part through its input.  And of the two buses only the selects are
 * configured here: the engine configures the lines for a program's devices, once this has
 * returned.  The two lines of I2C are moved and let go: the converter of the microphones keeps
 * its supply through a reset of the chip, and with it what an earlier program set up.
 *
 * SMLM_TDECK_SEED_SELECT_FIRST drives the card's select before the supply is on,
 * SMLM_TDECK_SEED_SELECT_LEFT leaves it as the reset does, and
 * SMLM_TDECK_SEED_SELECT_PULLED only pulls the radio's up.
 */

#include "board.h"
#include "smlm_zephyr.h"
#include "smlm_zephyr_ready.h"

static void
settle(void)
{
	const uint64_t until = smlm_zephyr_now() +
	    (uint64_t)smlm_zephyr_tick_hz * SMLM_TDECK_SETTLING_MS / 1000 + 1;

	while (smlm_zephyr_now() < until)
		smlm_zephyr_idle_until(until);
}

/*
 * The light's pad is low before its driver has supply, so the screen never lights up.  Every
 * select is driven high and stays so but in an exchange of its own part: a part that no
 * program names has nothing else to keep it off the bus.
 */
void
smlm_zephyr_start_parts(void)
{
#ifdef SMLM_TDECK_SEED_SELECT_FIRST
	smlm_zephyr_pin_drive(SMLM_TDECK_CARD_SELECT, true);
#endif
	smlm_zephyr_pin_drive(SMLM_TDECK_BACKLIGHT, false);
	smlm_zephyr_pin_drive(SMLM_TDECK_SUPPLY, true);
	settle();
	smlm_tdeck_converter_off();
	smlm_zephyr_pin_drive(SMLM_TDECK_SCREEN_SELECT, true);
#ifndef SMLM_TDECK_SEED_SELECT_LEFT
	smlm_zephyr_pin_drive(SMLM_TDECK_CARD_SELECT, true);
#endif
#ifndef SMLM_TDECK_SEED_SELECT_PULLED
	smlm_zephyr_pin_drive(SMLM_TDECK_RADIO_SELECT, true);
#else
	smlm_zephyr_pin_claim(SMLM_TDECK_RADIO_SELECT, true, false);
#endif
}
