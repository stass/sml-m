/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The alarm at the lowest priority (timer.h), for the drivers of the port that wait
 * for a time: the chip has four, too few for one each.  Every user has one time, and
 * the timer's alarm is set to the first of them.
 */

#include "chip_registers.h"
#include "core.h"
#include "rp2.h"
#include "timer.h"

static uint64_t times[SMLM_RP2_SHARED_USERS] = {
	[SMLM_RP2_SHARED_BUS] = SMLM_NEVER,
	[SMLM_RP2_SHARED_SERIAL] = SMLM_NEVER,
	[SMLM_RP2_SHARED_SERIAL + 1] = SMLM_NEVER };
static_assert(SMLM_RP2_SHARED_USERS == SMLM_RP2_SHARED_SERIAL + 2);

static uint64_t
first(void)
{
	uint64_t at = SMLM_NEVER;

	for (uint32_t user = 0; user < SMLM_RP2_SHARED_USERS; user++)
		if (times[user] < at)
			at = times[user];
	return (at);
}

void
smlm_rp2_shared_alarm(uint32_t user, uint64_t at)
{
	const uint32_t line = SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_SHARED);

	times[user] = at;
#ifndef SMLM_RP2_SEED_LAST_TIME_TAKEN
	/* Left out by a seeded fault: the alarm is the user's that asked last. */
	at = first();
#endif
	if (at == SMLM_NEVER) {
		hw_clear_bits(&SMLM_CHIP_TIMER->inte, 1u << SMLM_RP2_ALARM_SHARED);
		smlm_core_line_off(line);
		smlm_rp2_alarm_off(SMLM_RP2_ALARM_SHARED);
		return;
	}
	hw_set_bits(&SMLM_CHIP_TIMER->inte, 1u << SMLM_RP2_ALARM_SHARED);
	smlm_rp2_alarm_arm(SMLM_RP2_ALARM_SHARED, at);
	smlm_core_line_on(line);
}

/* A user whose time has come sets its next one, if it has one, as it is called. */
void
smlm_rp2_shared_irq(void)
{
	uint64_t now;

	if (!smlm_rp2_alarm_reached(SMLM_RP2_ALARM_SHARED, first()))
		return;
	now = smlm_rp2_now_us();
	for (uint32_t user = 0; user < SMLM_RP2_SHARED_USERS; user++) {
		if (now < times[user])
			continue;
		smlm_rp2_shared_alarm(user, SMLM_NEVER);
		if (user == SMLM_RP2_SHARED_BUS)
			smlm_rp2_bus_due();
		else
			smlm_rp2_serial_due(user - SMLM_RP2_SHARED_SERIAL);
	}
}
