/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The recorder of timed pulses of a board (recorder.c) and its entry in the board's
 * table, whose name on every board is PULSES: one recorder for the whole firmware, with
 * one turn at a time.  The board's board.h states the pad of its controller's clock, and
 * which pads it reaches.  Only a firmware with the recorder, SMLM_ZEPHYR_PULSES, has the
 * entry.
 */

#ifndef SMLM_ZEPHYR_RECORDER_H
#define	SMLM_ZEPHYR_RECORDER_H

#ifdef SMLM_ZEPHYR_PULSES

#include "board.h"
#include "pulse.h"
#include "smlm_kinds.h"
#include "smlm_zephyr.h"

/* The lines that programs can have at once. */
enum { SMLM_ZEPHYR_PULSE_LINES = 4 };

/*
 * A turn's samples: those of its time, behind the most that are taken before the pulse,
 * in whole words.
 */
enum {
	SMLM_ZEPHYR_TURN_SAMPLES = SMLM_PULSE_TURN / SMLM_ZEPHYR_SAMPLE_US + 1,
	SMLM_ZEPHYR_SAMPLE_WORDS = (SMLM_ZEPHYR_SAMPLES_AHEAD +
	    SMLM_ZEPHYR_TURN_SAMPLES + 31) / 32
};

/*
 * A line's place: its state, and the samples of its turn, which the controller writes by
 * itself from a start to the report.  A program that names no line has none.
 */
typedef struct smlm_zephyr_timed_line {
	smlm_pulse_line_t	line;
	uint32_t		samples[SMLM_ZEPHYR_SAMPLE_WORDS];
} smlm_zephyr_timed_line_t;

extern smlm_bus_t	smlm_zephyr_recorder_unit;
extern smlm_ready_t	smlm_zephyr_recorder_ready[SMLM_ZEPHYR_PULSE_LINES];

/*
 * A line whose trigger is its own pad pulses that: the pulse pulls the pad low and lets
 * go of it.  Else the pulse drives the trigger's pad high.
 */
void	smlm_zephyr_recorder_attach(smlm_pulse_line_t *line);

/*
 * Whether no line has a turn that is to end.  Until then the controller can write a
 * line's samples, whoever has the memory.  A reset takes the exchanges that wait away, so
 * behind the end of the programs it is so for the rest of one turn at the most.
 */
bool	smlm_zephyr_recorder_quiet(void);

/*
 * The check of the recorder's unit: 0, or the number here for a line with a pad that the
 * chip's blocks do not reach or that a PWM channel of the board's holds.
 */
enum { SMLM_ZEPHYR_PULSE_PAD_NOT_REACHED = 1 };
smlm_unit_check_t	smlm_zephyr_recorder_check;

/* The recorder's unit, which has the pad of its clock, if any; and its entry. */
#define	SMLM_ZEPHYR_RECORDER_UNIT					\
	{ .pins = (const uint16_t[]){ (uint16_t)SMLM_ZEPHYR_PULSE_CLOCK }, \
	    .pin_count = SMLM_ZEPHYR_PULSE_CLOCK == SMLM_ZEPHYR_NO_PAD ? 0 : 1, \
	    .check = smlm_zephyr_recorder_check }
#define	SMLM_ZEPHYR_RECORDER_ENTRY(in)					\
	SMLM_PULSE_ENTRY_OF((in), "PULSES", &smlm_zephyr_recorder_unit,	\
	    smlm_zephyr_recorder_attach, SMLM_ZEPHYR_PULSE_LINES,	\
	    smlm_zephyr_recorder_ready, SMLM_ZEPHYR_PULSE_PLACE),
#ifndef SMLM_ZEPHYR_SEED_PLACE_WITHOUT_SAMPLES
#define	SMLM_ZEPHYR_PULSE_PLACE		sizeof(smlm_zephyr_timed_line_t)
#else
/* Seeded fault: the samples lie behind the line's place. */
#define	SMLM_ZEPHYR_PULSE_PLACE		sizeof(smlm_pulse_line_t)
#endif

#else

#define	SMLM_ZEPHYR_RECORDER_UNIT	{ .pin_count = 0 }
#define	SMLM_ZEPHYR_RECORDER_ENTRY(in)

#endif /* SMLM_ZEPHYR_PULSES */

#endif /* !SMLM_ZEPHYR_RECORDER_H */
