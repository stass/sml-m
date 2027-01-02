/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the port's drivers of a shared unit (bus.h) have in common: the unit's lock, which
 * masks every interrupt; for hardware whose turns end by themselves, when the turn at it
 * began; and for hardware that handlers feed, how long nothing could feed it.  A turn of
 * the first sort is only ever as old as the longest, so one that stands is a failure of the
 * firmware or of the chip, which the port's feed answers with the reset.
 */

#ifndef SMLM_RP2_UNIT_TURN_H
#define	SMLM_RP2_UNIT_TURN_H

#include <stdbool.h>
#include <stdint.h>

#include "rp2.h"
#include "smlmicro.h"

typedef struct smlm_bus smlm_bus_t;

uint32_t	smlm_rp2_unit_lock(smlm_bus_t *unit);
void		smlm_rp2_unit_unlock(smlm_bus_t *unit, uint32_t before);

/* The units whose turns grow old, and the age at which one of theirs stands. */
enum { SMLM_RP2_TURN_SPI, SMLM_RP2_TURN_PULSES, SMLM_RP2_TURNS };
enum { SMLM_RP2_TURN_STANDS_US = 1000000 };

/*
 * The low half of the time at which each one's turn began, or 0 with none.  It is told as
 * the odd microsecond at that time or before it, which is never 0 and never still to come.
 * The feed comes often, so no turn is as old as a lap of that half.
 */
extern volatile uint32_t	smlm_rp2_turns[SMLM_RP2_TURNS];

static inline void
smlm_rp2_turn_begins(uint32_t unit)
{
	smlm_rp2_turns[unit] = ((uint32_t)smlm_rp2_now_us() - 1u) | 1u;
}

static inline void
smlm_rp2_turn_ends(uint32_t unit)
{
#ifndef SMLM_RP2_SEED_ENDED_TURN_STANDS
	smlm_rp2_turns[unit] = 0;
#else
	/* Seeded fault: a turn that has ended grows old too. */
	(void)unit;
#endif
}

/* Whether a turn stands. */
bool		smlm_rp2_turn_stands(void);

/*
 * The microseconds since the start for which the flash was erased or written and no
 * handler ran (flash.c).  Changed by the thread alone, with every interrupt masked.
 */
extern uint64_t	smlm_rp2_held_us;

/* What of that time a bound leaves out. */
static inline uint64_t
smlm_rp2_left_out_us(void)
{
#ifndef SMLM_RP2_SEED_HELD_COUNTS
	return (smlm_rp2_held_us);
#else
	/* Seeded fault: the time of an operation on the flash is the part's. */
	return (0);
#endif
}

/*
 * The clock for a bound that a handler settles, as the one on a part's answer: it stands
 * while no handler can run, since that time says nothing of the part.
 */
static inline uint64_t
smlm_rp2_served_us(void)
{
	return (smlm_rp2_now_us() - smlm_rp2_left_out_us());
}

/*
 * The instant for an alarm at an instant of that clock, or SMLM_NEVER.  Where the clock
 * stands meanwhile the alarm comes early, and whoever armed it arms it again.
 */
static inline uint64_t
smlm_rp2_alarm_for(uint64_t served_us)
{
	return (served_us == SMLM_NEVER ? SMLM_NEVER :
	    served_us + smlm_rp2_left_out_us());
}

#endif /* !SMLM_RP2_UNIT_TURN_H */
