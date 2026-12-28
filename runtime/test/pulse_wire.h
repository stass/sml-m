/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The pads of timed lines as their parts see them, each with a trigger.  A case states
 * what each part does at its line's pad in the turn that comes next, and whoever plays a
 * recorder reads that level and tells of all that it does to a pad.  Times are in
 * microseconds.
 */

#ifndef SMLM_PULSE_WIRE_H
#define	SMLM_PULSE_WIRE_H

#include <stdbool.h>
#include <stdint.h>

#include "smlmicro.h"

/* The lines of one recorder, and the most changes of a part in one turn. */
enum { PULSE_LINES = 2, PULSE_CHANGES_MOST = 128 };

/* What a recorder owes the pads, by the name of its breach. */
typedef enum {
	PULSE_WIRE_HOLDS,
	PULSE_WRONG_PAD,	/* one moves that is no trigger, or is let go of
				   that is no line's */
	PULSE_NOT_ALONE,	/* a trigger rises while another is high */
	PULSE_REPORTED_SOON	/* the turn, before its pulse was over */
} smlm_pulse_breach_t;

/*
 * What a part does from the moment at which its pulse begins: the level then, and when
 * it changes, each behind the one before it.
 */
typedef struct {
	bool		high;
	uint32_t	count;
	uint32_t	at[PULSE_CHANGES_MOST];
} smlm_pulse_play_t;

/* A trigger, which nothing drives until its line is attached. */
typedef enum { PULSE_FLOATS, PULSE_LOW, PULSE_HIGH } smlm_pulse_level_t;

typedef struct {
	/*
	 * Stated: the pads of each line, and the lines' ready flags, by which a report
	 * is seen.  A case takes a line's signal before that line's next exchange.
	 */
	uint32_t		 pads[PULSE_LINES];
	uint32_t		 triggers[PULSE_LINES];
	const smlm_ready_t	*ready;
	smlm_pulse_play_t	 plays[PULSE_LINES];

	/* Seen, from all zero on. */
	smlm_pulse_breach_t	 breach;	/* the first one */
	bool			 let_go[PULSE_LINES];
	smlm_pulse_level_t	 levels[PULSE_LINES];	/* of the triggers */
	uint64_t		 rose[PULSE_LINES];
	uint32_t		 pulses[PULSE_LINES];	/* that are over */
	uint32_t		 length[PULSE_LINES];	/* of the last one */
} smlm_pulse_wire_t;

/* A line's pad is let go, with its pull up and its input on. */
void	smlm_pulse_wire_let_go(smlm_pulse_wire_t *wire, uint32_t pad);

/* A trigger's pad is driven at a time. */
void	smlm_pulse_wire_trigger(smlm_pulse_wire_t *wire, uint32_t pad,
	    bool high, uint64_t at);

/* The line that listens at the pad, or PULSE_LINES. */
uint32_t	smlm_pulse_wire_line(const smlm_pulse_wire_t *wire,
		    uint32_t pad);

/* Whether every line is let go and every trigger low. */
bool	smlm_pulse_wire_rests(const smlm_pulse_wire_t *wire);

/* The name of a breach, as it stands above. */
const char	*smlm_pulse_breach_name(smlm_pulse_breach_t breach);

#endif /* !SMLM_PULSE_WIRE_H */
