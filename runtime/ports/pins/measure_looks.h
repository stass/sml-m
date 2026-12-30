/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What looks at pads (looks.h) cost a board and how late they come, measured over twelve
 * lines of one pad that count what they are told.
 *
 * The thread works all the while in a loop whose passes are counted, each of which does the
 * same in every stretch.  What the unit takes
 * of the processor is what the passes lose against those of a stretch in which nothing is
 * listened to and all else is the same, so it holds the entries of the interrupts and
 * whatever a port or a kernel puts around a handler.  It is told as a share of the passes
 * of a board that does nothing else.
 *
 * No wire is needed: the first pad follows the pull that the board gives it, and where
 * every pad is to change at every look, the answers of the port's level are turned over
 * from look to look.
 */

#ifndef SMLM_MEASURE_LOOKS_H
#define	SMLM_MEASURE_LOOKS_H

#include <stdbool.h>
#include <stdint.h>

#include "looks.h"

/* ---------------------------------------------------------------- the measurement's */

/*
 * Measures once, from thread mode, and says what it found.  A further run has no stretch of
 * the board alone and is held against the first run's.  Answers whether looks came in
 * every stretch that counts them and in which a pad changes.
 */
bool		smlm_measure_looks_run(void);

/*
 * What the port's two handlers call around the whole of their work, with what the beginning
 * answered handed to the end.
 */
uint32_t	smlm_measure_looks_timer_begins(void);
void		smlm_measure_looks_timer_ends(uint32_t began);
uint32_t	smlm_measure_looks_report_begins(void);
void		smlm_measure_looks_report_ends(uint32_t began);

/*
 * What the port's lock calls once interrupts are masked, and its unlock before they are
 * no longer: for how long the unit keeps every other handler out.
 */
void		smlm_measure_looks_locked(void);
void		smlm_measure_looks_unlocks(void);

/* What the port's level answers for a pad that has this one. */
bool		smlm_measure_looks_level(bool high);

/* ---------------------------------------------------------------------- the board's */

/* A stretch of the measurement, as far as the board does something for it. */
typedef struct smlm_measure_looks_stretch {
	uint32_t seconds;
	bool	 busy;		/* the console writes all the while, where it can */
	bool	 probed;		/* an interrupt of a higher priority comes again and again */
} smlm_measure_looks_stretch_t;

/* The unit, with its port, and the pads, which are inputs already. */
extern smlm_looks_t	smlm_measure_looks_unit;
extern const uint32_t	smlm_measure_looks_pads[SMLM_LOOKS_PADS];
extern const uint32_t	smlm_measure_looks_tick_hz;
/* Whether the console writes by interrupts, so that a busy one has a stretch. */
extern const bool	smlm_measure_looks_writes;

/* A count of the processor's cycles, of which the low 24 bits are told. */
uint32_t	smlm_measure_looks_cycles(void);

/* Pulls the first pad up or down. */
void		smlm_measure_looks_pull(bool up);

/* Begins what the board does beside the looks from then on: a panel, a radio. */
void		smlm_measure_looks_beside_begins(void);

/* What the board does beside the thread's work, once in each pass. */
void		smlm_measure_looks_beside(const smlm_measure_looks_stretch_t *stretch,
		    uint64_t now);

/* The board's own figures: counted from the beginning of a stretch, and said behind it. */
void		smlm_measure_looks_stretch_begins(const smlm_measure_looks_stretch_t *stretch);
void		smlm_measure_looks_stretch_ends(const smlm_measure_looks_stretch_t *stretch);
void		smlm_measure_looks_stretch_says(const smlm_measure_looks_stretch_t *stretch);

/* One line of text, and one of a name and a number. */
void		smlm_measure_looks_say(const char *text);
void		smlm_measure_looks_say_value(const char *name, uint32_t value);

#endif /* !SMLM_MEASURE_LOOKS_H */
