/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The pads of timed lines as their parts see them.  A case states what each part does at
 * its line's pad in the turn that comes next, and whoever plays a recorder reads that
 * level and tells of all that it does to a pad.  Times are in microseconds.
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
	PULSE_WRONG_PAD,	/* one moves on which no pulse is played, or is
				   let go of that is no line's */
	PULSE_DRIVEN_HIGH,	/* a line's pad, which its part pulls low */
	PULSE_NOT_ALONE,	/* a pulse begins while another plays */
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

/*
 * What a recorder does to a pad, which floats until its line is attached; let go, it has
 * its pull up and its input on.
 */
typedef enum {
	PULSE_FLOATS,
	PULSE_LET_GO,
	PULSE_LOW,
	PULSE_HIGH
} smlm_pulse_level_t;

typedef struct {
	/*
	 * Stated: the pads of each line, whose trigger is its own pad where it has none
	 * of its part's, and the lines' ready flags, by which a report is seen.  A case
	 * takes a line's signal before that line's next exchange.
	 */
	uint32_t		 pads[PULSE_LINES];
	uint32_t		 triggers[PULSE_LINES];
	const smlm_ready_t	*ready;
	smlm_pulse_play_t	 plays[PULSE_LINES];

	/* Seen, from all zero on. */
	smlm_pulse_breach_t	 breach;	/* the first one */
	smlm_pulse_level_t	 lines[PULSE_LINES];
	smlm_pulse_level_t	 levels[PULSE_LINES];	/* of the triggers */
	bool			 plays_now[PULSE_LINES];
	uint64_t		 began[PULSE_LINES];
	uint32_t		 pulses[PULSE_LINES];	/* that are over */
	uint32_t		 length[PULSE_LINES];	/* of the last one */
} smlm_pulse_wire_t;

/* A recorder does this to a pad at a time. */
void	smlm_pulse_wire_set(smlm_pulse_wire_t *wire, uint32_t pad,
	    smlm_pulse_level_t level, uint64_t at);

/* Whether the line pulses its own pad. */
bool	smlm_pulse_wire_on_itself(const smlm_pulse_wire_t *wire,
	    uint32_t line);

/*
 * What is seen at the line's pad from the moment at which a pulse of so many microseconds
 * begins: this play of its part, and where the line pulses its own pad, a wire that is low
 * for as long as either of the two pulls it.
 */
smlm_pulse_play_t	smlm_pulse_wire_seen(const smlm_pulse_wire_t *wire,
			    uint32_t line, uint32_t pulse,
			    const smlm_pulse_play_t *play);

/* The line that listens at the pad, or PULSE_LINES. */
uint32_t	smlm_pulse_wire_line(const smlm_pulse_wire_t *wire,
		    uint32_t pad);

/* Whether every line is let go and every trigger low. */
bool	smlm_pulse_wire_rests(const smlm_pulse_wire_t *wire);

/* The name of a breach, as it stands above. */
const char	*smlm_pulse_breach_name(smlm_pulse_breach_t breach);

#endif /* !SMLM_PULSE_WIRE_H */
