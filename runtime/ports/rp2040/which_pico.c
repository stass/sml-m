/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Which of two boards the firmware runs on, the Raspberry Pi Pico or the Pico W,
 * by the difference that the maker documents (Connecting to the Internet with
 * Raspberry Pi Pico W-series, "Which hardware am I running on?"): with GPIO 25 low,
 * GPIO 29 has a third of the supply on a Pico and about 0 V on a Pico W.
 *
 * On a Pico GPIO 25 is the LED, which stays dark, and GPIO 29 the middle of a
 * divider of 200 and 100 kilohms with a capacitor of 1 nF.  On a Pico W GPIO 25 is
 * the wireless chip's select, which that chip, without power, does not see, and
 * the gate of a transistor: low, it cuts the divider off from the supply, and a
 * resistor of 10 kilohms alone holds GPIO 29 at ground.
 *
 * A Pico that is fed at its 3.3 V contact, with its own regulator off, has no
 * supply to divide.  So the pad's pull-up, of 50 to 80 kilohms, is on as well: it
 * lifts the 10 kilohms to 0.55 V at the most, and the divider, even of no supply,
 * to 1.5 V at the least.
 */

#include "analog.h"
#include "board.h"
#include "rp2040.h"
#include "which_pico.h"

enum {
	/* The wireless chip's power on a Pico W, with no pull on the board. */
	WIRELESS_POWER = 23,
	LED_OR_SELECT = 25,
	SUPPLY_INPUT = 3,
	/* Fifteen times the 67 microseconds of the divider and its capacitor. */
	SETTLE_US = 1000,
	/* A count of 4,095 for 3.3 V, between 683 and 1,861. */
	BETWEEN = 1200,
};

bool
smlm_rp2040_is_pico_w(void)
{
	uint64_t from;
	bool is_pico_w;

	smlm_pin_release(LED_OR_SELECT);
	smlm_pin_drive(LED_OR_SELECT, false);
	smlm_analog_claim(SUPPLY_INPUT);
#ifndef SMLM_RP2040_SEED_NO_PULL_UP
	/* Seeded fault: without this, a Pico without a supply is a Pico W. */
	smlm_rp2040_analog_pull_up(SUPPLY_INPUT);
#endif
	from = smlm_rp2040_now_us();
	while (smlm_rp2040_now_us() < from + SETTLE_US)
		continue;
	is_pico_w = smlm_analog_count(SUPPLY_INPUT) < BETWEEN;
	smlm_rp2040_analog_off();
	smlm_pin_release(SMLM_RP2040_FIRST_ANALOG + SUPPLY_INPUT);
	smlm_pin_release(LED_OR_SELECT);
	if (is_pico_w) {
#ifndef SMLM_RP2040_SEED_POWER_NOT_TAKEN
		/* Seeded fault: without this, the pin is not the processor's. */
		smlm_pin_release(WIRELESS_POWER);
#endif
		smlm_pin_drive(WIRELESS_POWER, false);
	}
	return (is_pico_w);
}
