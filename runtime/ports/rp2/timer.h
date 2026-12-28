/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The timer's alarms, private to the port and its test device.  Each alarm
 * has an interrupt line of its number.
 */

#ifndef SMLM_RP2_TIMER_H
#define SMLM_RP2_TIMER_H

#include <stdint.h>

#include "chip.h"
#include "chip_registers.h"

/* Who has which alarm. */
enum {
	SMLM_RP2_ALARM_ENGINE = 0,
	SMLM_RP2_ALARM_WAKE = 1,
	SMLM_RP2_ALARM_DEVICE = 2,
	SMLM_RP2_ALARM_SHARED = 3,	/* the drivers' */
	SMLM_RP2_ALARMS = 4,
};

/* The interrupt line of an alarm. */
#define SMLM_RP2_ALARM_LINE(alarm)	(SMLM_CHIP_TIMER_LINE + (alarm))

/*
 * arm makes the alarm interrupt once the counter has reached at, and off
 * stops it and clears an interrupt it raised.  reached, for the handler,
 * lowers the interrupt and tells whether at has come; a match short of it,
 * laps early, arms the alarm again.  Called with interrupts masked, but for
 * reached.
 */
void	smlm_rp2_alarm_arm(uint32_t alarm, uint64_t at);
void	smlm_rp2_alarm_off(uint32_t alarm);
bool	smlm_rp2_alarm_reached(uint32_t alarm, uint64_t at);

/*
 * The users of the alarm that the drivers share (shared_alarm.c): the I2C bus, and
 * each UART's serial line.  A user has one time, for which shared_alarm takes at in
 * place of the one before, with interrupts masked or in a handler of the lowest
 * priority; with SMLM_NEVER it has none.  Once the time has come, the user's function
 * is called, smlm_rp2_bus_due or smlm_rp2_serial_due, and has none until it sets one.
 */
enum {
	SMLM_RP2_SHARED_BUS,
	SMLM_RP2_SHARED_SERIAL,
	SMLM_RP2_SHARED_USERS = SMLM_RP2_SHARED_SERIAL + SMLM_CHIP_UARTS
};
void	smlm_rp2_shared_alarm(uint32_t user, uint64_t at);

#endif
