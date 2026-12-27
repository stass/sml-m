/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The case of the button: held, it stops the feed, and the watchdog resets the chip
 * within its period.  In the second step the pad is held as a program holds it, by the
 * glue's own claim of it with the pull up and a wait for its low level.
 *
 * The seed is a feeder that reads no button: the step then ends itself.
 */

#include <stdbool.h>

#include <zephyr/kernel.h>

#include <mdk/nrf.h>

#include "banglejs2.h"
#include "cases.h"
#include "smlm_zephyr.h"

/* The letters. */
enum {
	NOBODY_HOLDS_THE_PAD = 'a',
	A_PROGRAM_HOLDS_THE_PAD,
};

/* The pad as the glue counts them, 32 to a port. */
enum { PAD = 32 + SMLM_BANGLEJS2_BUTTON };

const char smlm_case_name[] = "button";

/* The program is told of a press. */
void
smlm_zephyr_pin_changed(uint32_t pin)
{
	ARG_UNUSED(pin);
	SMLM_REHEARSAL->running.noted++;
}

void
smlm_case_begin(uint32_t step)
{
	if (step == A_PROGRAM_HOLDS_THE_PAD) {
		smlm_zephyr_pin_claim(PAD, true, false);
		smlm_zephyr_pin_ask(PAD, false);
	}
}

/* Notes how long the button has been held, from the pass that first saw it. */
void
smlm_case_turn(uint32_t step)
{
	static int64_t since;
	static bool held;
	uint32_t ms;

	if (step != NOBODY_HOLDS_THE_PAD && step != A_PROGRAM_HOLDS_THE_PAD)
		return;
	if ((SMLM_BANGLEJS2_BUTTON_PORT->IN >> SMLM_BANGLEJS2_BUTTON & 1u) != 0) {
		held = false;
		return;
	}
	if (!held) {
		held = true;
		since = k_uptime_get();
	}
	ms = (uint32_t)(k_uptime_get() - since);
	SMLM_REHEARSAL->running.waited_ms = ms;
	if (ms >= SMLM_REHEARSAL_MOST_MS)
		smlm_rehearsal_end();
}

smlm_clock_left_t
smlm_case_clock(uint32_t step)
{
	ARG_UNUSED(step);
	return (SMLM_CLOCK_BY_WATCHDOG);
}

void
smlm_case_say(char *text, size_t bytes)
{
	ARG_UNUSED(bytes);
	text[0] = '\0';
}
