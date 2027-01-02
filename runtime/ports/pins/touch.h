/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Pads that feel a finger, on every port: the one driver of the kind Touch.pad, and the rows
 * of which a board's table is made.  What a port gives it is in touch_port.h.
 *
 * Such a pad has a large resistor to the supply.  Pulled low and let go it is high again
 * after a time that grows with what hangs on it, and a finger is the most of that.  So a
 * look at a pad is that time.  The hum of the supply can hold a pad down for a look or lift
 * it, so a finger is there once three looks in a row say so, and gone once three in a row say
 * that.  The time that the pad needs by itself is learned: it is the shortest that three looks
 * in a row did not pass.
 *
 * The pads have turns, one behind the other, in a round of SMLM_TOUCH_TURNS.  A pad is low
 * in the turn before its own, in which a finger is emptied too, and comes up in its own.  So
 * one pad at a time is timed.
 */

#ifndef SMLM_TOUCH_H
#define	SMLM_TOUCH_H

#include <stdbool.h>
#include <stdint.h>

#include "pins.h"
#include "smlm_kind_Touch_pad.h"
#include "touch_port.h"

/* What a pad has between its turns, and in the turn before its own and in its own. */
typedef enum { SMLM_TOUCH_RESTS, SMLM_TOUCH_LOW, SMLM_TOUCH_RISES } smlm_touch_stage_t;

/* The place of a pad.  Each time is in steps, a turn's at the most. */
typedef struct smlm_touch {
	smlm_ready_t		*ready;
	smlm_touch_stage_t	 stage;
	uint16_t		 longer;	/* looks above its own time, less those against it */
	uint8_t			 own;		/* its own time, or a turn's until it is known */
	uint8_t			 looks[SMLM_TOUCH_LOOKS];	/* the last ones, by place_next */
	uint8_t			 place_next;
	uint8_t			 turn;
	bool			 is_down;
} smlm_touch_t;

/* The driver, whose state for a pad is its turn. */
extern smlm_ready_t	smlm_touch_ready[SMLM_TOUCH_TURNS];
extern smlm_kinds_calls_Touch_pad_t smlm_touch_calls;
smlm_device_configure_t	smlm_touch_configure;
smlm_device_reset_t	smlm_touch_reset;
extern const uint8_t	smlm_touch_every_end[SMLM_KINDS_ENDS_Touch_pad];

/*
 * A row ROW(id, printed, pin) of the board's list of such pads, whose places in the list are
 * their turns: the turn's number, the pin of the turn, the unit's number, the unit and the
 * entry.
 */
#define	SMLM_TOUCH_NUMBER(id, printed, pin)	SMLM_TOUCH_TURN_##id,
#define	SMLM_TOUCH_PIN(id, printed, pin)				\
	[SMLM_TOUCH_TURN_##id] = SMLM_PIN_CHECKED(pin),
#define	SMLM_TOUCH_UNIT_NUMBER(id, printed, pin)	SMLM_TOUCH_UNIT_##id,
#define	SMLM_TOUCH_UNIT(id, printed, pin)				\
	[SMLM_TOUCH_UNIT_##id] = {					\
	    .pins = (const uint16_t[]){ (pin) }, .pin_count = 1 },
#define	SMLM_TOUCH_ENTRY(id, printed, pin)				\
	{ .kind = &smlm_kinds_table[SMLM_KINDS_KIND_Touch_pad],		\
	    .calls = smlm_touch_calls, .reset = smlm_touch_reset,	\
	    .state = SMLM_NUMBER_STATE(SMLM_TOUCH_TURN_##id),		\
	    .configure = smlm_touch_configure,				\
	    .ready = &smlm_touch_ready[SMLM_TOUCH_TURN_##id],		\
	    .name = (printed), .ends = smlm_touch_every_end,		\
	    .end_count = SMLM_KINDS_ENDS_Touch_pad,			\
	    .unit = SMLM_TOUCH_UNIT_##id, .places = 1,			\
	    .storage = { .fixed = sizeof(smlm_touch_t) } },

#endif /* !SMLM_TOUCH_H */
