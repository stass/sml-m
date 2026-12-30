/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A port of the looks for tests: a clock of microseconds, pads whose wires change by a
 * list of stretches, a timer, and handlers that run as late as a test says.  The clock
 * stands while a handler runs.
 */

#ifndef LOOKS_MODEL_H
#define	LOOKS_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "looks.h"

/* What the chip has for the level that a pad is asked for. */
typedef enum looks_chip {
	/*
	 * It interrupts while the pad has the level, and keeps no note of it: a handler
	 * that is late is entered all the same.
	 */
	LOOKS_CHIP_LEVEL,
	/* It latches the edge, and the asking looks at the pad and reports itself. */
	LOOKS_CHIP_LATCH,
	LOOKS_CHIPS
} looks_chip_t;

/*
 * A pad and its wire, which keeps its level for gaps[0], then the other for gaps[1] and
 * so on, for good behind the last one or, where again is set, from the first one on.
 */
typedef struct looks_pad {
	const uint32_t	*gaps;
	uint32_t	 gap_count;
	uint32_t	 gap;
	bool		 again;
	uint64_t	 next;		/* the wire's next change */
	bool		 high;
	bool		 asked;
	bool		 wanted;	/* the level that is asked for */
	bool		 pending;	/* a handler is to run */
	uint64_t	 entered_at;	/* when it does */
} looks_pad_t;

typedef struct looks_model {
	smlm_looks_t	looks;		/* first: a port's call is handed it */
	looks_chip_t	chip;
	uint64_t	now;
	uint64_t	alarm;
	uint64_t	alarm_at;	/* when its handler runs */
	looks_pad_t	pads[SMLM_LOOKS_PADS];
	uint32_t	late;		/* of each handler, at the most */
	bool		late_varies;	/* from none to late, by a fixed series */
	uint32_t	series;
	bool		restless;	/* each reading of a pad finds it changed */
	uint32_t	calls;		/* of level, ask and forget */
	uint32_t	change_at;	/* the call before which pad 0 changes, or 0 */

	/* What was counted. */
	uint32_t	entries;	/* of the pads' handlers */
	uint32_t	looks_made;	/* by the timer */
	uint32_t	nearest;	/* two of those, in microseconds */
	uint64_t	looked_at;
	uint32_t	alarms;		/* set to a time */
	uint32_t	asked;
	uint32_t	unlocked;	/* calls outside the lock */
	uint32_t	depth;		/* of the lock */
} looks_model_t;

/* A model of the chip at time 0, whose pads are high and rest for good. */
void	looks_model_open(looks_model_t *model, looks_chip_t chip);

/* Gives the pad's wire its stretches, from now on. */
void	looks_model_wire(looks_model_t *model, uint32_t pad,
    const uint32_t gaps[], uint32_t gap_count, bool again);

/* Changes the pad's level now. */
void	looks_model_change(looks_model_t *model, uint32_t pad);

/* Lets the time pass, with every handler that comes in it. */
void	looks_model_run(looks_model_t *model, uint64_t us);

/* Runs the timer's handler, as if it had been due before the timer was set anew. */
void	looks_model_stale_alarm(looks_model_t *model);

/* Whether nothing is asked for and no timer is set. */
bool	looks_model_quiet(const looks_model_t *model);

#endif /* !LOOKS_MODEL_H */
