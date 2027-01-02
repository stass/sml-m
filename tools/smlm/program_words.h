/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What smlm says of the faults of a program on a board, of the values that it keeps there
 * and of its refusal, from the board's report: in the words of the project file that the
 * program was built from, or where project is NULL in the report's own numbers.  image is
 * what the program's image says of its faults.  Freestanding, for a board that a page
 * draws says the same.
 */

#ifndef SMLM_PROGRAM_WORDS_H
#define SMLM_PROGRAM_WORDS_H

#include <stdbool.h>

#include "fault_words.h"
#include "places.h"
#include "sink.h"
#include "slot_report.h"

/* The last words on a program that the board refused. */
#define	BOARD_RUNS_NOTHING						\
	"The board runs no program until this is put right.\n"

/*
 * Says what report has and was, the report before it, has not: each process that ended
 * by a fault, and what has gone wrong with the values that the program keeps.  Of a board
 * that gave the program less than usual for its data only a process that ran out of
 * memory says so: nobody can tell of another whether it ever will.
 */
void	board_say_changes(sink_t to, const fault_image_t *image,
    const project_t *project, const smlm_slot_report_t *was,
    const smlm_slot_report_t *report);

/* Says why the board refused the program, which is of the board's own release. */
void	board_say_refusal(sink_t to, const fault_image_t *image,
    const project_t *project, const smlm_slot_report_t *report);

/*
 * Whether the board refused the image as one that its SML/M does not run, and not over
 * a device that the project file states.
 */
bool	board_does_not_run(const project_t *project,
    const smlm_slot_report_t *report);

/*
 * Whether a program that stopped did so otherwise than by returning, or had a fault
 * after which the engine started nothing again.
 */
bool	board_has_fault(const smlm_slot_report_t *report);

#endif /* !SMLM_PROGRAM_WORDS_H */
