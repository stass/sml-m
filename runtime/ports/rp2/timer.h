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
 * A user of the alarm that the drivers share (shared_alarm.c), in the driver's own
 * storage: it joins as it is configured, so the alarm and the port's quiescing name
 * none of them, and one that no entry of the board's table reaches is not linked.
 * call is called with the user, at the lowest priority once its time has come, and
 * from thread mode as the port quiesces, when what may write an arena at any moment
 * has to end.
 *
 * join takes a user that is static and stays one, once however often it is called.
 * shared_alarm sets the user's time in place of the one before, with interrupts masked
 * or in a handler of the lowest priority; with SMLM_NEVER it has none.  A user whose
 * time has come has none until it sets one.  shared_end is the port's quiescing.
 */
typedef enum smlm_rp2_why {
	SMLM_RP2_TIME_HAS_COME,
	SMLM_RP2_ENGINE_ENDS
} smlm_rp2_why_t;
typedef struct smlm_rp2_user smlm_rp2_user_t;
struct smlm_rp2_user {
	uint64_t	 at;
	smlm_rp2_user_t	*next;
	void		(*call)(smlm_rp2_user_t *user, smlm_rp2_why_t why);
};
void	smlm_rp2_shared_join(smlm_rp2_user_t *user);
void	smlm_rp2_shared_alarm(smlm_rp2_user_t *user, uint64_t at);
void	smlm_rp2_shared_end(void);

#endif
