/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses (recorder.c), over which the driver of the kind (pulse.h)
 * has its lines: it plays one pulse on a pad and keeps the times for which a pad was low,
 * high, low, in turn, from the moment at which the pulse began.  One recorder for the
 * firmware, with one turn at a time.
 *
 * It has a programmable I/O block to itself, three of its state machines, one DMA channel
 * and the block's first interrupt, and none of the timer's alarms.
 *
 * Nothing breaks a turn off, the port's quiescing neither.  The interrupt's line goes off
 * in the handler of the end, which goes over the room once more before it returns to the
 * thread.  So the thread finds the port quiet once nothing writes the room, and no
 * sooner: at the latest SMLM_PULSE_TURN from the turn's start, a microsecond more for
 * each time that was asked for and did not come, and what the handler waits and takes;
 * and so long again for each exchange that waited.  Then the turn's pads are at rest too.
 */

#ifndef SMLM_RP2_RECORDER_H
#define	SMLM_RP2_RECORDER_H

#include "pulse.h"

/* The lines that programs can have at once. */
enum { SMLM_RP2_PULSE_LINES = 4 };

/* The unit that the lines share, its driver's part of the entry. */
extern smlm_bus_t	smlm_rp2_recorder_unit;
extern smlm_ready_t	smlm_rp2_recorder_ready[SMLM_RP2_PULSE_LINES];

/*
 * A line whose trigger is its own pad pulses that: the pulse pulls the pad low and lets
 * go of it.  Else the pulse drives the trigger's pad high.
 */
void			smlm_rp2_recorder_attach(smlm_pulse_line_t *line);

/*
 * The recorder of a board, whose name on every board is PULSES: its unit's number, its
 * unit, which has no pad, and its entry.
 */
#define	SMLM_RP2_RECORDER_NUMBER	SMLM_RP2_UNIT_PULSES,
#define	SMLM_RP2_RECORDER_UNIT						\
	[SMLM_RP2_UNIT_PULSES] = { .pin_count = 0 },
#define	SMLM_RP2_RECORDER_ENTRY						\
	SMLM_PULSE_ENTRY(SMLM_RP2_UNIT_PULSES, "PULSES",		\
	    &smlm_rp2_recorder_unit, smlm_rp2_recorder_attach,		\
	    SMLM_RP2_PULSE_LINES, smlm_rp2_recorder_ready),

#endif /* !SMLM_RP2_RECORDER_H */
