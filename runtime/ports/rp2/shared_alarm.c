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

#include <stddef.h>

#include "chip_registers.h"
#include "core.h"
#include "rp2.h"
#include "timer.h"

static smlm_rp2_user_t *users;

void
smlm_rp2_shared_join(smlm_rp2_user_t *user)
{
	for (const smlm_rp2_user_t *u = users; u != NULL; u = u->next)
		if (u == user)
			return;
	user->at = SMLM_NEVER;
	user->next = users;
	users = user;
}

static uint64_t
first(void)
{
	uint64_t at = SMLM_NEVER;

	for (const smlm_rp2_user_t *u = users; u != NULL; u = u->next)
		if (u->at < at)
			at = u->at;
	return (at);
}

void
smlm_rp2_shared_alarm(smlm_rp2_user_t *user, uint64_t at)
{
	const uint32_t line = SMLM_RP2_ALARM_LINE(SMLM_RP2_ALARM_SHARED);

	user->at = at;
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

void
smlm_rp2_shared_irq(void)
{
	uint64_t now;

	if (!smlm_rp2_alarm_reached(SMLM_RP2_ALARM_SHARED, first()))
		return;
	now = smlm_rp2_now_us();
	for (smlm_rp2_user_t *u = users; u != NULL; u = u->next)
		if (now >= u->at) {
			smlm_rp2_shared_alarm(u, SMLM_NEVER);
			u->call(u, SMLM_RP2_TIME_HAS_COME);
		}
}

void
smlm_rp2_shared_end(void)
{
	for (smlm_rp2_user_t *u = users; u != NULL; u = u->next)
		u->call(u, SMLM_RP2_ENGINE_ENDS);
}
