/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses (recorder.c): it plays one pulse on a pad and keeps
 * the times for which a pad was low, high, low, in turn, from the moment at which the
 * pulse began.  One recorder for the firmware, with one turn at a time.
 *
 * It has the second programmable I/O block to itself, two of its state machines, one
 * DMA channel and the block's first interrupt.
 */

#ifndef SMLM_RP2_RECORDER_H
#define	SMLM_RP2_RECORDER_H

#include <stdbool.h>
#include <stdint.h>

/*
 * What a turn lasts in microseconds from the beginning of its pulse, unless its reply
 * is whole and its pulse at an end sooner, and the longest pulse, which ends within it.
 */
#define	SMLM_RP2_TURN_US	65535
#define	SMLM_RP2_PULSE_MAX_US	65531

/*
 * The pads of a line.  The pulse pulls the line's own pad low and lets go of it, or
 * drives a trigger's high, where that is another pad.
 */
typedef struct smlm_rp2_line {
	uint32_t	heard;		/* the pad that is listened to */
	uint32_t	played;		/* the pulse's: the same, or a trigger's */
} smlm_rp2_line_t;

/*
 * A turn on a line.  The times are microseconds, one of 0 first where the pad was high
 * at the beginning.  The turn has the room for count of them until its end.
 */
typedef struct smlm_rp2_turn {
	smlm_rp2_line_t	 line;
	uint32_t	 pulse_us;	/* 0 moves no pad */
	uint32_t	 count;		/* the most times asked for */
	uint16_t	*times;
} smlm_rp2_turn_t;

/* How a turn ended: with so many times, or lost, with none. */
typedef struct smlm_rp2_reply {
	uint32_t	count;
	bool		lost;
} smlm_rp2_reply_t;

/*
 * The line's pads at rest: its own let go, with the pad's pull-up on, and a trigger
 * low.  Not during a turn of this line.
 */
void	smlm_rp2_recorder_configure(smlm_rp2_line_t line);

/*
 * Begins a turn on a configured line.  No other is under way.  The caller has held the
 * pulse to its longest and the count to the room: neither is judged here.
 */
void	smlm_rp2_recorder_start(const smlm_rp2_turn_t *turn);

/*
 * From the recorder's interrupt handler: whether the turn has ended, and how.  Then
 * nothing of it is at work or pending, so the next may start at once.  An interrupt
 * that stayed pending behind its turn is no end.
 */
bool	smlm_rp2_recorder_end(smlm_rp2_reply_t *reply);

#endif /* !SMLM_RP2_RECORDER_H */
