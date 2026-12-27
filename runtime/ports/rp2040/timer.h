/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The timer's alarms, private to the port and its test device.  Each alarm
 * has an interrupt line of its number.
 */

#ifndef SMLM_RP2040_TIMER_H
#define SMLM_RP2040_TIMER_H

#include <stdint.h>

#include "chip_registers.h"

/* Who has which alarm. */
enum {
	SMLM_RP2040_ALARM_ENGINE = 0,
	SMLM_RP2040_ALARM_WAKE = 1,
	SMLM_RP2040_ALARM_DEVICE = 2,
	SMLM_RP2040_ALARM_BUS = 3,	/* the I2C bus's */
	SMLM_RP2040_ALARMS = 4,
};

/* The interrupt line of an alarm. */
#define SMLM_RP2040_ALARM_LINE(alarm)	(SMLM_CHIP_TIMER_LINE + (alarm))

/*
 * arm makes the alarm interrupt once the counter has reached at, and off
 * stops it and clears an interrupt it raised.  reached, for the handler,
 * lowers the interrupt and tells whether at has come; a match short of it,
 * laps early, arms the alarm again.  Called with interrupts masked, but for
 * reached.
 */
void	smlm_rp2040_alarm_arm(uint32_t alarm, uint64_t at);
void	smlm_rp2040_alarm_off(uint32_t alarm);
bool	smlm_rp2040_alarm_reached(uint32_t alarm, uint64_t at);

#endif
